#include "sd_host.h"
#include "../block/private.h"

#include <nuttx/kmalloc.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/device.h>

#include <string.h>

#define SD_BLOCK_READ  0x0201u
#define SD_BLOCK_WRITE 0x0202u
#define SD_BLOCK_FLUSH 0x0203u

struct sd_block_context
{
  os_descriptor_id host;
  os_descriptor_id block;
  os_sd_card_info card;
};

static os_result sd_block_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_STORAGE, 0, 0};
  return result;
}

static os_result sd_block_check_card(const struct sd_block_context *context)
{
  os_sd_card_info current;
  os_result result = sd_host_card_snapshot(context->host, &current);

  if (result.code != OS_OK)
    {
      return result;
    }

  return current.card_id == context->card.card_id &&
         current.media_generation == context->card.media_generation ?
         sd_block_result(OS_OK) : sd_block_result(OS_REMOVED);
}

static os_result sd_block_describe(void *arg, os_block_caps *out)
{
  const struct sd_block_context *context = arg;

  if (context == NULL || out == NULL)
    {
      return sd_block_result(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  out->abi.abi_size = sizeof(*out);
  out->abi.abi_major = 1;
  out->capability_mask = (1u << 0) | (1u << 2) | (1u << 4);
  if (!context->card.write_protected)
    {
      out->capability_mask |= 1u << 1;
    }

  out->max_blocks_per_request = 1;
  return sd_block_result(OS_OK);
}

static os_result sd_block_initialize(void *arg, os_descriptor_id descriptor)
{
  const struct sd_block_context *context = arg;
  return context != NULL && context->block == descriptor ?
         sd_block_check_card(context) : sd_block_result(OS_INVALID_ARGUMENT);
}

static os_result sd_block_geometry(void *arg, os_block_geometry *out)
{
  const struct sd_block_context *context = arg;

  if (context == NULL || out == NULL)
    {
      return sd_block_result(OS_INVALID_ARGUMENT);
    }

  memset(out, 0, sizeof(*out));
  out->block_count = context->card.block_count;
  out->media_generation = context->card.media_generation;
  out->block_bytes = context->card.block_bytes;
  out->physical_block_bytes = context->card.block_bytes;
  out->write_protected = context->card.write_protected;
  return sd_block_result(OS_OK);
}

static os_result sd_block_start(void *arg,
                                const os_block_backend_plan *plan)
{
  const struct sd_block_context *context = arg;
  os_block_backend_notice notice;
  os_result result;

  if (context == NULL || plan == NULL || plan->marker == 0 ||
      plan->route != OS_BLOCK_ROUTE_FORWARDED)
    {
      return sd_block_result(OS_INVALID_ARGUMENT);
    }

  result = sd_block_check_card(context);
  if (result.code != OS_OK)
    {
      return result;
    }

  if (plan->operation == SD_BLOCK_READ ||
      plan->operation == SD_BLOCK_WRITE)
    {
      return plan->block_count == 1 && plan->block_bytes == 512 ?
             sd_host_sector_start(context->host, plan, context->block) :
             sd_block_result(OS_INVALID_ARGUMENT);
    }

  if (plan->operation != SD_BLOCK_FLUSH)
    {
      return sd_block_result(OS_UNSUPPORTED);
    }

  /* The block queue is ordered; each completed SD write already passed
   * CMD13 ready and real host quiescence before reaching this barrier. */
  memset(&notice, 0, sizeof(notice));
  notice.marker = plan->marker;
  notice.status = sd_block_result(OS_OK);
  notice.unit_kind = 1;
  notice.notice_kind = 2;
  result = os_block_backend_report(context->block, &notice);
  if (result.code != OS_OK)
    {
      return result;
    }

  notice.notice_kind = 3;
  return os_block_backend_report(context->block, &notice);
}

static os_result sd_block_stop(void *arg, os_request_id marker)
{
  const struct sd_block_context *context = arg;
  return context == NULL ? sd_block_result(OS_INVALID_ARGUMENT) :
         sd_host_sector_stop(context->host, marker);
}

static os_result sd_block_shutdown(void *arg)
{
  return arg == NULL ? sd_block_result(OS_INVALID_ARGUMENT) :
         sd_block_result(OS_OK);
}

static void sd_block_retire_context(void *arg)
{
  kmm_free(arg);
}

static const os_block_backend_ops g_sd_block_ops =
{
  .abi = {sizeof(os_block_backend_ops), 1, 0},
  .describe = sd_block_describe,
  .initialize = sd_block_initialize,
  .start = sd_block_start,
  .request_stop = sd_block_stop,
  .get_geometry = sd_block_geometry,
  .shutdown = sd_block_shutdown
};

os_result sd_block_register_instance(os_descriptor_id block,
                                     os_descriptor_id host,
                                     const os_sd_card_info *card)
{
  struct sd_block_context *context;
  os_result result;

  if (block == 0 || host == 0 || card == NULL || card->card_id == 0 ||
      card->media_generation == 0 || card->block_count == 0 ||
      card->block_bytes != 512 || card->write_protected > 1)
    {
      return sd_block_result(OS_INVALID_ARGUMENT);
    }

  context = kmm_zalloc(sizeof(*context));
  if (context == NULL)
    {
      return sd_block_result(OS_NO_MEMORY);
    }

  context->block = block;
  context->host = host;
  context->card = *card;
  result = block_backend_register_forwarded(block, &g_sd_block_ops,
                                             context,
                                             sd_block_retire_context);
  if (result.code != OS_OK)
    {
      kmm_free(context);
    }

  return result;
}
