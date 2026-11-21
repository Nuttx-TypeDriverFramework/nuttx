#include <nuttx/config.h>
#include <generated/typed/product_profile.h>

#if defined(CONFIG_TYPED_DRIVER_FRAMEWORK) && OS_CFG_CONSOLES_COUNT > 0
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <nuttx/fs/fs.h>
#include <nuttx/irq.h>
#include "../core/session_private.h"
#include "private.h"

static int console_fd_close(struct file *filep);
static ssize_t console_fd_read(struct file *filep, char *buffer,
                               size_t length);
static ssize_t console_fd_write(struct file *filep, const char *buffer,
                                size_t length);
static int console_fd_poll(struct file *filep, struct pollfd *fds,
                           bool setup);

static const struct file_operations g_console_fd_ops =
{
  .close = console_fd_close,
  .read = console_fd_read,
  .write = console_fd_write,
  .poll = console_fd_poll,
};

static struct inode g_console_fd_inode =
{
  .i_crefs = 1,
  .i_flags = FSNODEFLAG_TYPE_DRIVER,
  .u.i_ops = &g_console_fd_ops,
};

static int console_fd_errno(os_result result)
{
  switch (result.code)
    {
      case OS_TIMEOUT: return -ETIMEDOUT;
      case OS_BUSY: return -EBUSY;
      case OS_NO_MEMORY: return -ENOMEM;
      case OS_UNAVAILABLE:
      case OS_REMOVED: return -ENODEV;
      case OS_INVALID_ARGUMENT: return -EINVAL;
      case OS_CANCELLED: return -ECANCELED;
      case OS_UNSUPPORTED: return -ENOTSUP;
      default: return -EIO;
    }
}

void os_console_fd_notify(struct os_console *console, pollevent_t events)
{
  irqstate_t flags = spin_lock_irqsave(&g_console_lock);
  uint32_t i;

  for (i = 0; i < console->poll_capacity; i++)
    {
      struct os_console_poll_waiter *waiter = &console->poll_waiters[i];
      if (waiter->fds == NULL)
        {
          continue;
        }

      if ((events & POLLHUP) != 0 ||
          ((events & POLLIN) != 0 &&
           waiter->owner->direction == 1 &&
           console->input_route == CONSOLE_ROUTE_STDIO) ||
          ((events & POLLOUT) != 0 &&
           waiter->owner->direction == 2 &&
           console->state == CONSOLE_OPEN &&
           !nxmutex_is_locked(&console->tx_lock)))
        {
          pollevent_t ready = events;
          if ((events & POLLHUP) != 0 &&
              waiter->owner->direction == 1 &&
              console->input_route == CONSOLE_ROUTE_STDIO &&
              (waiter->owner->cursor != NULL || console->queued != 0))
            {
              ready |= POLLIN;
            }

          poll_notify(&waiter->fds, 1, ready);
        }
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
}

os_result os_console_create_stdio_fd(os_console *console,
                                      uint32_t direction, int32_t *out_fd)
{
  struct os_console_fd_desc *desc = NULL;
  irqstate_t flags;
  uint32_t i;
  int fd;
  int ret;
  uint32_t error_code = OS_NO_MEMORY;
  bool wake;

  if (console == NULL || out_fd == NULL ||
      (direction != 1 && direction != 2))
    {
      return (os_result){OS_INVALID_ARGUMENT, OS_DOMAIN_CORE, 0, 0};
    }

  *out_fd = -1;
  if (os_typed_in_dispatcher() || up_interrupt_context())
    {
      return (os_result){OS_INVALID_CONTEXT, OS_DOMAIN_CORE, 0, 0};
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_OPEN)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return (os_result){OS_UNAVAILABLE, OS_DOMAIN_CORE, 0, 0};
    }

  if ((direction == 1 && console->read_fd_used <
       console->read_fd_capacity) ||
      (direction == 2 && console->write_fd_used <
       console->write_fd_capacity))
    {
      for (i = 0; i < console->fd_capacity; i++)
        {
          if (!console->fd_descs[i].used)
            {
              desc = &console->fd_descs[i];
              desc->used = true;
              desc->console = console;
              desc->direction = direction;
              desc->cursor = NULL;
              desc->offset = 0;
              console->fd_refs++;
              if (direction == 1)
                {
                  console->read_fd_used++;
                }
              else
                {
                  console->write_fd_used++;
                }

              break;
            }
        }
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  if (desc == NULL)
    {
      return (os_result){OS_NO_MEMORY, OS_DOMAIN_CORE, 0, 0};
    }

  ret = nxmutex_init(&desc->read_lock);
  if (ret < 0)
    {
      error_code = OS_IO_ERROR;
      goto undo_desc;
    }

  fd = file_allocate_from_inode(&g_console_fd_inode,
                                 direction == 1 ? O_RDONLY : O_WRONLY,
                                 0, desc, 0);
  if (fd < 0)
    {
      nxmutex_destroy(&desc->read_lock);
      goto undo_desc;
    }

  flags = spin_lock_irqsave(&g_console_lock);
  if (console->state != CONSOLE_OPEN)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      close(fd);
      return (os_result){OS_UNAVAILABLE, OS_DOMAIN_CORE, 0, 0};
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  *out_fd = fd;
  return (os_result){OS_OK, OS_DOMAIN_CORE, 0, 0};

undo_desc:
  flags = spin_lock_irqsave(&g_console_lock);
  desc->used = false;
  console->fd_refs--;
  if (direction == 1)
    {
      console->read_fd_used--;
    }
  else
    {
      console->write_fd_used--;
    }

  wake = console->close_waiters != 0;
  spin_unlock_irqrestore(&g_console_lock, flags);
  if (wake)
    {
      nxsem_post(&console->changed);
    }

  return (os_result){error_code, OS_DOMAIN_CORE, 0, 0};
}

static int console_fd_close(struct file *filep)
{
  struct os_console_fd_desc *desc = filep->f_priv;
  struct os_console *console = desc->console;
  irqstate_t flags;
  bool wake;
  uint32_t i;

  flags = spin_lock_irqsave(&g_console_lock);
  if (desc->cursor != NULL)
    {
      desc->cursor->state = CONSOLE_SLOT_FREE;
      desc->cursor = NULL;
    }

  for (i = 0; i < console->poll_capacity; i++)
    {
      if (console->poll_waiters[i].owner == desc)
        {
          if (console->poll_waiters[i].fds != NULL)
            {
              console->poll_waiters[i].fds->priv = NULL;
            }

          console->poll_waiters[i].fds = NULL;
          console->poll_waiters[i].owner = NULL;
        }
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  nxmutex_destroy(&desc->read_lock);

  flags = spin_lock_irqsave(&g_console_lock);
  console->fd_refs--;
  if (desc->direction == 1)
    {
      console->read_fd_used--;
    }
  else
    {
      console->write_fd_used--;
    }

  desc->used = false;
  wake = console->close_waiters != 0;
  spin_unlock_irqrestore(&g_console_lock, flags);
  if (wake)
    {
      nxsem_post(&console->changed);
    }

  return 0;
}

static ssize_t console_fd_read(struct file *filep, char *buffer,
                               size_t length)
{
  struct os_console_fd_desc *desc = filep->f_priv;
  struct os_console *console = desc->console;
  struct os_console_packet_lease *slot;
  irqstate_t flags;
  size_t count;
  int ret;

  if (desc->direction != 1 || (buffer == NULL && length != 0))
    {
      return -EBADF;
    }

  if (length == 0)
    {
      return 0;
    }

  ret = nxmutex_lock(&desc->read_lock);
  if (ret < 0)
    {
      return ret;
    }

  for (;;)
    {
      flags = spin_lock_irqsave(&g_console_lock);
      if (desc->cursor == NULL &&
          console->input_route == CONSOLE_ROUTE_STDIO &&
          console->queued != 0)
        {
          uint32_t index = console->first;
          desc->cursor = &console->slots[index];
          desc->cursor->state = CONSOLE_SLOT_LEASED;
          console->first = desc->cursor->next;
          console->queued--;
          if (console->queued == 0)
            {
              console->last = UINT32_MAX;
            }
        }

      slot = desc->cursor;
      if (slot != NULL)
        {
          count = slot->length - desc->offset;
          if (count > length)
            {
              count = length;
            }

          spin_unlock_irqrestore(&g_console_lock, flags);
          memcpy(buffer, slot->bytes + desc->offset, count);
          flags = spin_lock_irqsave(&g_console_lock);
          desc->offset += count;
          if (desc->offset == slot->length)
            {
              slot->state = CONSOLE_SLOT_FREE;
              desc->cursor = NULL;
              desc->offset = 0;
            }

          spin_unlock_irqrestore(&g_console_lock, flags);
          nxmutex_unlock(&desc->read_lock);
          return count;
        }

      if (console->state != CONSOLE_OPEN)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          nxmutex_unlock(&desc->read_lock);
          return 0;
        }

      if ((filep->f_oflags & O_NONBLOCK) != 0)
        {
          spin_unlock_irqrestore(&g_console_lock, flags);
          nxmutex_unlock(&desc->read_lock);
          return -EAGAIN;
        }

      console->waiters++;
      spin_unlock_irqrestore(&g_console_lock, flags);
      ret = nxsem_wait(&console->ready);
      flags = spin_lock_irqsave(&g_console_lock);
      console->waiters--;
      spin_unlock_irqrestore(&g_console_lock, flags);
      if (ret < 0)
        {
          nxmutex_unlock(&desc->read_lock);
          return ret;
        }
    }
}

static ssize_t console_fd_write(struct file *filep,
                                const char *buffer, size_t length)
{
  struct os_console_fd_desc *desc = filep->f_priv;
  uint32_t written;
  os_result result;

  if (desc->direction != 2 || (buffer == NULL && length != 0))
    {
      return -EBADF;
    }

  if (length > UINT32_MAX)
    {
      return -EOVERFLOW;
    }

  result = os_console_write(desc->console, (const uint8_t *)buffer,
                            length, (os_deadline){UINT64_MAX}, &written);
  return written != 0 || result.code == OS_OK ? written :
         console_fd_errno(result);
}

static int console_fd_poll(struct file *filep, struct pollfd *fds,
                           bool setup)
{
  struct os_console_fd_desc *desc = filep->f_priv;
  struct os_console *console = desc->console;
  struct os_console_poll_waiter *slot = NULL;
  pollevent_t events = 0;
  irqstate_t flags;
  uint32_t i;

  flags = spin_lock_irqsave(&g_console_lock);
  if (!setup)
    {
      slot = fds->priv;
      if (slot != NULL && slot->fds == fds && slot->owner == desc)
        {
          slot->fds = NULL;
          slot->owner = NULL;
          fds->priv = NULL;
        }

      spin_unlock_irqrestore(&g_console_lock, flags);
      return 0;
    }

  for (i = 0; i < console->poll_capacity; i++)
    {
      if (console->poll_waiters[i].fds == NULL)
        {
          slot = &console->poll_waiters[i];
          slot->fds = fds;
          slot->owner = desc;
          fds->priv = slot;
          break;
        }
    }

  if (slot == NULL)
    {
      spin_unlock_irqrestore(&g_console_lock, flags);
      return -EBUSY;
    }

  if (console->state != CONSOLE_OPEN)
    {
      events = POLLHUP;
      if (desc->direction == 1 &&
          console->input_route == CONSOLE_ROUTE_STDIO &&
          (desc->cursor != NULL || console->queued != 0))
        {
          events |= POLLIN;
        }
    }
  else if (desc->direction == 1 &&
           console->input_route == CONSOLE_ROUTE_STDIO &&
           (desc->cursor != NULL || console->queued != 0))
    {
      events = POLLIN;
    }
  else if (desc->direction == 2 &&
           !nxmutex_is_locked(&console->tx_lock))
    {
      events = POLLOUT;
    }

  if (events != 0)
    {
      poll_notify(&fds, 1, events);
    }

  spin_unlock_irqrestore(&g_console_lock, flags);
  return 0;
}
#endif
