/* Pure validation of a snapshot-owned QSPI option aggregate. */
#include <nuttx/typed/qspi.h>

#include <stdint.h>

static os_result qspi_default_result(uint32_t code, uint32_t detail)
{
  os_result result = { code, OS_DOMAIN_MEMORY, 0, detail };
  return result;
}

static int qspi_span_valid(uint32_t total, uint32_t offset,
                           uint32_t count, uint32_t stride,
                           uint32_t alignment)
{
  if (count == 0)
    {
      return offset == 0;
    }

  return offset >= sizeof(os_qspi_options) && stride != 0 &&
         alignment != 0 && offset % alignment == 0 &&
         offset <= total && count <= (total - offset) / stride;
}

static int qspi_width_valid(uint32_t width)
{
  return width == 1 || width == 2 || width == 4 || width == 8;
}

static int qspi_phase_valid(const os_qspi_value_phase *phase)
{
  if (phase->width == 0)
    {
      return phase->bit_count == 0 && phase->value == 0;
    }

  if (!qspi_width_valid(phase->width) ||
      (phase->rate != OS_QSPI_SDR && phase->rate != OS_QSPI_DTR) ||
      (phase->bit_count != 8 && phase->bit_count != 16 &&
       phase->bit_count != 24 && phase->bit_count != 32))
    {
      return 0;
    }

  return phase->value < (UINT64_C(1) << phase->bit_count);
}

os_result os_qspi_validate_options(const os_qspi_options *view,
                                   uint32_t view_bytes)
{
  const uint8_t *base = (const uint8_t *)view;
  const os_qspi_command_template *templates;
  const os_qspi_window_desc *windows;
  const uint32_t *init_templates;
  uint32_t i;
  uint32_t j;

  if (view == NULL || view_bytes < sizeof(*view) ||
      view->abi.abi_size != sizeof(*view) ||
      view->abi.abi_major != 1 || view->abi.abi_minor != 0 ||
      view->total_bytes != view_bytes || view->binding_version == 0 ||
      view->desired_clock_hz == 0 || view->target_capacity_bytes == 0 ||
      view->address_bits == 0 || view->address_bits > 64 ||
      view->page_bytes == 0 || view->erase_bytes == 0 ||
      view->templates_count > 256 || view->windows_count > 64 ||
      view->init_templates_count > 256 ||
      !qspi_span_valid(view_bytes, view->templates_offset,
                       view->templates_count,
                       sizeof(os_qspi_command_template),
                       _Alignof(os_qspi_command_template)) ||
      !qspi_span_valid(view_bytes, view->windows_offset,
                       view->windows_count, sizeof(os_qspi_window_desc),
                       _Alignof(os_qspi_window_desc)) ||
      !qspi_span_valid(view_bytes, view->init_templates_offset,
                       view->init_templates_count, sizeof(uint32_t),
                       _Alignof(uint32_t)))
    {
      return qspi_default_result(OS_INVALID_ARGUMENT, 0);
    }

  templates = view->templates_count == 0 ? NULL :
      (const os_qspi_command_template *)(base + view->templates_offset);
  windows = view->windows_count == 0 ? NULL :
      (const os_qspi_window_desc *)(base + view->windows_offset);
  init_templates = view->init_templates_count == 0 ? NULL :
      (const uint32_t *)(base + view->init_templates_offset);

  for (i = 0; i < view->templates_count; i++)
    {
      const os_qspi_command_template *template = &templates[i];
      if (!qspi_phase_valid(&template->instruction) ||
          !qspi_phase_valid(&template->address) ||
          !qspi_phase_valid(&template->alternate) ||
          (template->direction != OS_QSPI_DATA_NONE &&
           template->direction != OS_QSPI_DATA_TX &&
           template->direction != OS_QSPI_DATA_RX) ||
          (template->direction == OS_QSPI_DATA_NONE &&
           template->data_width != 0 &&
           !qspi_width_valid(template->data_width)) ||
          (template->direction != OS_QSPI_DATA_NONE &&
           !qspi_width_valid(template->data_width)) ||
          (template->data_rate != 0 &&
           template->data_rate != OS_QSPI_SDR &&
           template->data_rate != OS_QSPI_DTR) ||
          (template->direction != OS_QSPI_DATA_NONE &&
           template->data_rate == 0) ||
          template->dqs_enabled > 1 ||
          template->chip_select != view->chip_select)
        {
          return qspi_default_result(OS_INVALID_ARGUMENT, i + 1u);
        }
    }

  for (i = 0; i < view->init_templates_count; i++)
    {
      if (init_templates[i] >= view->templates_count ||
          templates[init_templates[i]].direction != OS_QSPI_DATA_NONE)
        {
          return qspi_default_result(OS_INVALID_ARGUMENT, i + 1u);
        }
    }

  for (i = 0; i < view->windows_count; i++)
    {
      const os_qspi_window_desc *window = &windows[i];
      if (window->window_id == 0 || window->backing_id == 0 ||
          window->write_template_present > 1 ||
          window->read_template_index >= view->templates_count ||
          (window->read_template_index < view->templates_count &&
           templates[window->read_template_index].direction !=
               OS_QSPI_DATA_RX) ||
          (window->write_template_present != 0 &&
           window->write_template_index >= view->templates_count) ||
          (window->write_template_present != 0 &&
           window->write_template_index < view->templates_count &&
           templates[window->write_template_index].direction !=
               OS_QSPI_DATA_TX) ||
          (window->write_template_present == 0 &&
           window->write_template_index != 0) ||
          ((window->access & OS_MEM_WRITE) != 0 &&
           window->write_template_present == 0) ||
          window->length == 0 ||
          window->target_offset > view->target_capacity_bytes ||
          window->length > view->target_capacity_bytes -
                           window->target_offset ||
          (window->access & (OS_MEM_READ | OS_MEM_WRITE | OS_MEM_EXECUTE)) == 0 ||
          (window->access & ~(OS_MEM_READ | OS_MEM_WRITE | OS_MEM_EXECUTE)) != 0)
        {
          return qspi_default_result(OS_INVALID_ARGUMENT, i + 1u);
        }

      for (j = 0; j < i; j++)
        {
          if (windows[j].window_id == window->window_id)
            {
              return qspi_default_result(OS_CONFIG_CONFLICT, i + 1u);
            }
        }
    }

  return qspi_default_result(OS_OK, 0);
}
