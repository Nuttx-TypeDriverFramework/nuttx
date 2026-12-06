#ifdef __NuttX__
#  include <nuttx/config.h>
#endif

#include <drivers/typed/core/internal.h>

#include <errno.h>
#include <time.h>

#ifdef __NuttX__
#  include <nuttx/clock.h>
#  include <nuttx/kmalloc.h>
#  include <nuttx/sched.h>
#else
#  include <stdlib.h>
#endif

#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
#  include <nuttx/typed/dma.h>
#endif

#ifndef CLOCK_MONOTONIC
#  define CLOCK_MONOTONIC 1
#endif

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

#ifdef __NuttX__
uint64_t os_typed_now_ns(void)
{
  struct timespec ts = { 0, 0 };

  clock_systime_timespec(&ts);
  if (ts.tv_sec < 0 || ts.tv_nsec < 0)
    {
      return 0u;
    }

  return (uint64_t)ts.tv_sec * UINT64_C(1000000000) + (uint64_t)ts.tv_nsec;
}

void os_typed_sleep_us(uint32_t us)
{
  if (us == 0u || up_interrupt_context())
    {
      return;
    }

  nxsched_usleep((useconds_t)us);
}
#endif

os_result os_typed_sem_wait_deadline(sem_t *sem,
                                     os_deadline deadline,
                                     uint8_t domain)
{
  int rc;

  if (sem == NULL)
    {
      return os_typed_res(OS_INVALID_ARGUMENT, domain, 0u, 0u);
    }

  if (up_interrupt_context())
    {
      return os_typed_res(OS_INVALID_CONTEXT, domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == 0u)
    {
      rc = nxsem_trywait(sem);
      if (rc == 0)
        {
          return OS_RESULT_OK;
        }

      return os_typed_res(rc == -EAGAIN ? OS_TIMEOUT : OS_IO_ERROR,
                          domain, 0u, 0u);
    }

  if (deadline.monotonic_ns == UINT64_MAX)
    {
      rc = nxsem_wait_uninterruptible(sem);
      return rc == 0 ? OS_RESULT_OK :
             os_typed_res(OS_IO_ERROR, domain, 0u, 0u);
    }

  {
    struct timespec abstime;
    uint64_t sec = deadline.monotonic_ns / UINT64_C(1000000000);
    uint64_t nsec = deadline.monotonic_ns % UINT64_C(1000000000);

    if (nxsem_trywait(sem) == 0)
      {
        return OS_RESULT_OK;
      }

    if (os_typed_now_ns() >= deadline.monotonic_ns)
      {
        return os_typed_res(OS_TIMEOUT, domain, 0u, 0u);
      }

    abstime.tv_sec = (time_t)sec;
    abstime.tv_nsec = (long)nsec;
    rc = nxsem_clockwait_uninterruptible(sem, CLOCK_MONOTONIC, &abstime);
    if (rc == 0)
      {
        return OS_RESULT_OK;
      }

    return os_typed_res(rc == -ETIMEDOUT ? OS_TIMEOUT : OS_IO_ERROR,
                        domain, 0u, 0u);
  }
}

void os_typed_sem_drain(sem_t *sem)
{
  if (sem == NULL)
    {
      return;
    }

  while (nxsem_trywait(sem) == 0)
    {
    }
}

void os_typed_sem_post_n(sem_t *sem, uint32_t count)
{
  uint32_t i;

  if (sem == NULL)
    {
      return;
    }

  for (i = 0u; i < count; i++)
    {
      (void)nxsem_post(sem);
    }
}

bool os_typed_irqs_disabled(void)
{
#ifdef __NuttX__
#  if defined(CONFIG_IRQCOUNT)
  FAR const struct tcb_s *rtcb = nxsched_self();
  if (rtcb != NULL && rtcb->irqcount > 0)
    {
      return true;
    }
#  endif

  {
    irqstate_t prev = up_irq_save();
    irqstate_t disabled = up_irq_save();
    up_irq_restore(prev);
    if (prev == disabled)
      {
        return true;
      }
  }
#endif

  return false;
}

void *os_typed_malloc(size_t size)
{
#ifdef __NuttX__
  return kmm_malloc(size);
#else
  return malloc(size);
#endif
}

void *os_typed_zalloc(size_t size)
{
#ifdef __NuttX__
  return kmm_zalloc(size);
#else
  return calloc(1u, size);
#endif
}

void os_typed_free(void *ptr)
{
#ifdef __NuttX__
  kmm_free(ptr);
#else
  free(ptr);
#endif
}

uint32_t os_typed_dma_align_bytes(void)
{
#if !defined(__NuttX__) || defined(CONFIG_OS_DMA)
  uint32_t line = os_dma_cache_line_bytes();
  return line > 4u ? line : 4u;
#else
  return 4u;
#endif
}

bool os_typed_ascii_ieq(const char *a, const char *b)
{
  if (a == NULL || b == NULL)
    {
      return false;
    }

  while (*a != '\0' && *b != '\0')
    {
      unsigned char ca = (unsigned char)*a++;
      unsigned char cb = (unsigned char)*b++;
      if (ca >= (unsigned char)'A' && ca <= (unsigned char)'Z')
        {
          ca = (unsigned char)(ca + ('a' - 'A'));
        }
      if (cb >= (unsigned char)'A' && cb <= (unsigned char)'Z')
        {
          cb = (unsigned char)(cb + ('a' - 'A'));
        }
      if (ca != cb)
        {
          return false;
        }
    }

  return (*a == '\0' && *b == '\0');
}

uint32_t os_typed_crc32_ieee_update(uint32_t crc,
                                    const uint8_t *data,
                                    size_t len)
{
  size_t i;

  if (data == NULL)
    {
      return crc;
    }

  for (i = 0u; i < len; i++)
    {
      uint32_t b = (uint32_t)data[i];
      int bit;

      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          if ((crc & 1u) != 0u)
            {
              crc = (crc >> 1) ^ UINT32_C(0xEDB88320);
            }
          else
            {
              crc >>= 1;
            }
        }
    }

  return crc;
}

uint32_t os_typed_crc32_ieee(const uint8_t *data, size_t len)
{
  return os_typed_crc32_ieee_update(UINT32_C(0xFFFFFFFF), data, len) ^
         UINT32_C(0xFFFFFFFF);
}
