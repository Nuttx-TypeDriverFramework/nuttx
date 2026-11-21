#include "sd_protocol.h"

#include <stdint.h>
#include <string.h>

enum sd_stage
{
  SD_CMD0,
  SD_CMD8,
  SD_CMD55_OCR,
  SD_ACMD41,
  SD_CMD2,
  SD_CMD3,
  SD_CMD9,
  SD_CMD7,
  SD_CMD16,
  SD_CMD55_SCR,
  SD_ACMD51,
  SD_CMD55_WIDTH,
  SD_ACMD6,
  SD_READY
};

#define SD_R1_ERRORS UINT32_C(0xfdffe008)
#define SD_OCR_BUSY UINT32_C(0x80000000)
#define SD_OCR_CCS UINT32_C(0x40000000)
#define SD_OCR_27_TO_36 UINT32_C(0x00ff8000)
#define SD_MAX_OCR_POLLS 1000u

static uint32_t sd_csd_bits(const uint32_t words[4], unsigned int high,
                            unsigned int low);

static os_result sd_protocol_result(uint32_t code)
{
  os_result result = {code, OS_DOMAIN_STORAGE, 0, 0};
  return result;
}

os_result sd_protocol_begin(struct sd_protocol_state *state,
                            uint32_t allowed_width_mask,
                            uint32_t signal_microvolt)
{
  if (state == NULL || (allowed_width_mask & 1u) == 0 ||
      (allowed_width_mask & ~3u) != 0 ||
      signal_microvolt < 2700000 || signal_microvolt > 3600000)
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  memset(state, 0, sizeof(*state));
  state->allowed_width_mask = allowed_width_mask;
  state->signal_microvolt = signal_microvolt;
  state->selected_width = 1;
  return sd_protocol_result(OS_OK);
}

os_result sd_protocol_next(const struct sd_protocol_state *state,
                           struct sd_protocol_command *command)
{
  static const struct sd_protocol_command commands[] =
  {
    {0, 0, 0, 0}, {8, 0x1aa, 1, 0}, {55, 0, 1, 0},
    {41, SD_OCR_27_TO_36 | SD_OCR_CCS, 1, 0},
    {2, 0, 2, 0}, {3, 0, 1, 0}, {9, 0, 2, 0},
    {7, 0, 3, 0}, {16, 512, 1, 0}, {55, 0, 1, 0},
    {51, 0, 1, 8}, {55, 0, 1, 0}, {6, 2, 1, 0}
  };

  if (state == NULL || command == NULL || state->stage > SD_READY)
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  if (state->stage == SD_READY)
    {
      return sd_protocol_result(OS_NOT_FOUND);
    }

  *command = commands[state->stage];
  if (state->stage == SD_CMD55_SCR || state->stage == SD_CMD55_WIDTH ||
      state->stage == SD_CMD9 || state->stage == SD_CMD7)
    {
      command->argument = state->rca << 16;
    }

  if (state->stage == SD_ACMD41 && !state->cmd8_ok)
    {
      command->argument &= ~SD_OCR_CCS;
    }

  return sd_protocol_result(OS_OK);
}

os_result sd_protocol_accept(struct sd_protocol_state *state,
                             const os_sd_command_response *response)
{
  os_result result;
  uint32_t value;
  uint32_t expected_bits;

  if (state == NULL || response == NULL || state->stage >= SD_READY)
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  if (state->stage == SD_CMD8 && response->status.code == OS_TIMEOUT)
    {
      state->stage = SD_CMD55_OCR;
      return sd_protocol_result(OS_OK);
    }

  if (response->status.code != OS_OK)
    {
      return response->status;
    }

  expected_bits = state->stage == SD_CMD0 ? 0 :
                  (state->stage == SD_CMD2 || state->stage == SD_CMD9 ?
                   128 : 32);
  if (response->valid_response_bits != expected_bits)
    {
      return sd_protocol_result(OS_IO_ERROR);
    }

  value = response->response_words[0];
  if (state->stage != SD_CMD0 && state->stage != SD_CMD8 &&
      state->stage != SD_ACMD41 && state->stage != SD_CMD2 &&
      state->stage != SD_CMD3 && state->stage != SD_CMD9 &&
      (value & SD_R1_ERRORS) != 0)
    {
      return sd_protocol_result(OS_IO_ERROR);
    }

  switch (state->stage)
    {
      case SD_CMD0:
        state->stage = SD_CMD8;
        break;

      case SD_CMD8:
        if ((value & 0xfff) != 0x1aa)
          {
            return sd_protocol_result(OS_UNSUPPORTED);
          }

        state->stage = SD_CMD55_OCR;
        state->cmd8_ok = 1;
        break;

      case SD_CMD55_OCR:
        if ((value & (1u << 5)) == 0)
          {
            return sd_protocol_result(OS_UNSUPPORTED);
          }

        state->stage = SD_ACMD41;
        break;

      case SD_ACMD41:
        state->ocr = value;
        if ((value & SD_OCR_27_TO_36) == 0)
          {
            return sd_protocol_result(OS_UNSUPPORTED);
          }

        if ((value & SD_OCR_BUSY) == 0)
          {
            if (++state->ocr_polls >= SD_MAX_OCR_POLLS)
              {
                return sd_protocol_result(OS_TIMEOUT);
              }

            state->stage = SD_CMD55_OCR;
            return sd_protocol_result(OS_PENDING);
          }

        state->block_addressed = (value & SD_OCR_CCS) != 0;
        if (state->block_addressed && !state->cmd8_ok)
          {
            return sd_protocol_result(OS_IO_ERROR);
          }
        state->stage = SD_CMD2;
        break;

      case SD_CMD2:
        state->stage = SD_CMD3;
        break;

      case SD_CMD3:
        state->rca = value >> 16;
        if (state->rca == 0 || (value & 0xe000) != 0)
          {
            return sd_protocol_result(OS_IO_ERROR);
          }

        state->stage = SD_CMD9;
        break;

      case SD_CMD9:
        if ((sd_csd_bits(response->response_words, 127, 126) == 1) !=
            (state->block_addressed != 0))
          {
            return sd_protocol_result(OS_IO_ERROR);
          }

        result = sd_protocol_parse_csd(response, &state->block_count,
                                       &state->write_protected);
        if (result.code != OS_OK)
          {
            return result;
          }

        if (state->block_count == 0)
          {
            return sd_protocol_result(OS_UNSUPPORTED);
          }

        state->stage = SD_CMD7;
        break;

      case SD_CMD7:
        state->stage = state->block_addressed ? SD_CMD55_SCR : SD_CMD16;
        break;

      case SD_CMD16:
        state->stage = SD_CMD55_SCR;
        break;

      case SD_CMD55_SCR:
        if ((value & (1u << 5)) == 0)
          {
            return sd_protocol_result(OS_IO_ERROR);
          }

        state->stage = SD_ACMD51;
        break;

      case SD_ACMD51:
        if ((state->scr[0] >> 4) != 0 ||
            (state->scr[1] & 1u) == 0)
          {
            return sd_protocol_result(OS_UNSUPPORTED);
          }

        state->stage = (state->allowed_width_mask & 2u) != 0 &&
                       (state->scr[1] & 4u) != 0 ?
                       SD_CMD55_WIDTH : SD_READY;
        break;

      case SD_CMD55_WIDTH:
        if ((value & (1u << 5)) == 0)
          {
            return sd_protocol_result(OS_IO_ERROR);
          }

        state->stage = SD_ACMD6;
        break;

      case SD_ACMD6:
        state->selected_width = 4;
        state->stage = SD_READY;
        break;

      default:
        return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  return sd_protocol_result(OS_OK);
}

os_result sd_protocol_card(const struct sd_protocol_state *state,
                           os_sd_card_info *card)
{
  if (state == NULL || card == NULL || state->stage != SD_READY)
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  memset(card, 0, sizeof(*card));
  card->block_count = state->block_count;
  card->block_bytes = 512;
  card->protocol = 1;
  card->bus_width_bits = state->selected_width;
  card->write_protected = state->write_protected;
  return sd_protocol_result(OS_OK);
}

static uint32_t sd_csd_bits(const uint32_t words[4], unsigned int high,
                            unsigned int low)
{
  uint32_t value = 0;
  unsigned int bit;

  for (bit = high + 1; bit > low;)
    {
      bit--;
      value = (value << 1) | ((words[(127 - bit) / 32] >> (bit % 32)) & 1u);
    }

  return value;
}

os_result sd_protocol_parse_csd(const os_sd_command_response *response,
                                uint64_t *block_count,
                                uint32_t *write_protected)
{
  uint32_t structure;
  uint32_t c_size;
  uint32_t block_length_shift;
  uint32_t multiplier;
  uint64_t bytes;

  if (response == NULL || block_count == NULL || write_protected == NULL)
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  if (response->status.code != OS_OK)
    {
      return response->status;
    }

  if (response->valid_response_bits != 128)
    {
      return sd_protocol_result(OS_IO_ERROR);
    }

  structure = sd_csd_bits(response->response_words, 127, 126);
  if (structure == 1)
    {
      c_size = sd_csd_bits(response->response_words, 69, 48);
      *block_count = ((uint64_t)c_size + 1) * 1024;
    }
  else if (structure == 0)
    {
      c_size = sd_csd_bits(response->response_words, 73, 62);
      block_length_shift = sd_csd_bits(response->response_words, 83, 80);
      multiplier = sd_csd_bits(response->response_words, 49, 47);
      if (block_length_shift < 9 || block_length_shift > 11)
        {
          return sd_protocol_result(OS_UNSUPPORTED);
        }

      bytes = ((uint64_t)c_size + 1) << (multiplier + 2 +
                                          block_length_shift);
      *block_count = bytes / 512;
    }
  else
    {
      return sd_protocol_result(OS_UNSUPPORTED);
    }

  *write_protected = sd_csd_bits(response->response_words, 13, 13) |
                     sd_csd_bits(response->response_words, 12, 12);
  return sd_protocol_result(OS_OK);
}

os_result sd_protocol_sector_argument(uint64_t lba, uint32_t block_addressed,
                                      uint32_t *argument)
{
  if (argument == NULL || block_addressed > 1)
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  if (lba > UINT32_MAX / (block_addressed ? 1u : 512u))
    {
      return sd_protocol_result(OS_INVALID_ARGUMENT);
    }

  *argument = (uint32_t)(block_addressed ? lba : lba * 512);
  return sd_protocol_result(OS_OK);
}
