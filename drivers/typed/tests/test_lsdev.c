#include <nuttx/typed/dma.h>
#include <nuttx/typed/platform.h>

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef LSDEV_TEST_TMPDIR
#  error "LSDEV_TEST_TMPDIR must be defined by CMake"
#endif

extern int lsdev_run(int argc, char *const argv[], FILE *out, FILE *err);

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\nOUT:\n%s\nERR:\n%s\n", \
                  #cond, __FILE__, __LINE__, g_out_buf, g_err_buf); \
          return 1; \
        } \
    } \
  while (0)

/* Static .bss capture & fixture storage (zero large stack locals) */
static char g_out_buf[16384];
static char g_err_buf[4096];
static uint32_t g_cap_seq;

static const os_platform_boot_desc *g_stub_boot_desc;
static const char *g_stub_board_name;
static uint64_t g_stub_clock_hz;
static uint32_t g_stub_boot_flags;
static const os_device_desc *g_stub_devices;
static uint32_t g_stub_device_count;
static uint32_t g_stub_ov_device_count;
static uint32_t g_stub_ov_alias_count;
static const os_device_desc *g_stub_console;
static const char *g_stub_last_error;
static const char *g_stub_last_overlay_error;
static const os_memory_window *g_stub_boot_windows;
static uint32_t g_stub_boot_window_count;
static const os_memory_topology *g_stub_live_topo;

static os_platform_boot_desc g_bd;
static os_device_desc g_devs[24];
static os_device_desc g_ov_devs[8];
static os_alias_entry g_aliases[16];
static os_alias_entry g_ov_aliases[8];
static os_family_entry g_families[8];
static os_memory_window g_windows[10];
static os_memory_topology g_topo;
static os_resource g_resources[8];
static char g_long_name[128];

static const char *stub_block_bridge_path(const struct os_device_desc *dev)
{
  if (dev == NULL || os_device_state_load_acq(dev) != OS_DEVICE_STATE_READY)
    {
      return NULL;
    }
  if (dev->name != NULL && strcmp(dev->name, "sd0") == 0)
    {
      return "/dev/sd0";
    }
  if (dev->name != NULL && strcmp(dev->name, "dual0") == 0)
    {
      return "/dev/dual0";
    }
  return NULL;
}

static void reset_stubs(void)
{
  memset(&g_bd, 0, sizeof(g_bd));
  memset(g_devs, 0, sizeof(g_devs));
  memset(g_ov_devs, 0, sizeof(g_ov_devs));
  memset(g_aliases, 0, sizeof(g_aliases));
  memset(g_ov_aliases, 0, sizeof(g_ov_aliases));
  memset(g_families, 0, sizeof(g_families));
  memset(g_windows, 0, sizeof(g_windows));
  memset(&g_topo, 0, sizeof(g_topo));
  memset(g_resources, 0, sizeof(g_resources));

  g_stub_boot_desc = NULL;
  g_stub_board_name = "demo-board";
  g_stub_clock_hz = UINT64_C(480000000);
  g_stub_boot_flags = OS_BOOT_FLAG_NONE;
  g_stub_devices = g_devs;
  g_stub_device_count = 0u;
  g_stub_ov_device_count = 0u;
  g_stub_ov_alias_count = 0u;
  g_stub_console = NULL;
  g_stub_last_error = "";
  g_stub_last_overlay_error = "";
  g_stub_boot_windows = NULL;
  g_stub_boot_window_count = 0u;
  g_stub_live_topo = NULL;
}

const os_platform_boot_desc *os_platform_current_boot_desc(void)
{
  return g_stub_boot_desc;
}

const char *os_platform_board_name(void)
{
  return g_stub_board_name;
}

uint64_t os_platform_system_clock_hz(void)
{
  return g_stub_clock_hz;
}

uint32_t os_platform_get_boot_flags(void)
{
  return g_stub_boot_flags;
}

uint32_t os_platform_device_count(void)
{
  return g_stub_device_count + g_stub_ov_device_count;
}

const os_device_desc *os_platform_device_at(uint32_t index)
{
  if (index < g_stub_device_count)
    {
      if (g_stub_devices == NULL)
        {
          return NULL;
        }
      return &g_stub_devices[index];
    }

  index -= g_stub_device_count;
  if (index < g_stub_ov_device_count)
    {
      return &g_ov_devs[index];
    }

  return NULL;
}

const os_device_desc *os_platform_find_by_name(const char *name)
{
  uint32_t i;

  if (name == NULL)
    {
      return NULL;
    }

  if (g_stub_devices != NULL)
    {
      for (i = 0u; i < g_stub_device_count; i++)
        {
          if (g_stub_devices[i].name != NULL &&
              strcmp(g_stub_devices[i].name, name) == 0)
            {
              return &g_stub_devices[i];
            }
        }
    }

  for (i = 0u; i < g_stub_ov_device_count; i++)
    {
      if (g_ov_devs[i].name != NULL &&
          strcmp(g_ov_devs[i].name, name) == 0)
        {
          return &g_ov_devs[i];
        }
    }

  return NULL;
}

uint32_t os_platform_alias_count(void)
{
  if (g_stub_boot_desc == NULL)
    {
      return 0u;
    }

  return g_stub_boot_desc->alias_count + g_stub_ov_alias_count;
}

bool os_platform_alias_at(uint32_t index, os_alias_entry *out_entry)
{
  if (out_entry == NULL || g_stub_boot_desc == NULL)
    {
      return false;
    }

  if (index < g_stub_boot_desc->alias_count)
    {
      if (g_stub_boot_desc->aliases == NULL)
        {
          return false;
        }
      *out_entry = g_stub_boot_desc->aliases[index];
      return true;
    }

  index -= g_stub_boot_desc->alias_count;
  if (index < g_stub_ov_alias_count)
    {
      *out_entry = g_ov_aliases[index];
      return true;
    }

  return false;
}

const os_family_entry *os_platform_find_family(os_family_kind family)
{
  uint32_t i;

  if (g_stub_boot_desc == NULL || g_stub_boot_desc->families == NULL)
    {
      return NULL;
    }

  for (i = 0u; i < g_stub_boot_desc->family_count; i++)
    {
      if (g_stub_boot_desc->families[i].family == family)
        {
          return &g_stub_boot_desc->families[i];
        }
    }

  return NULL;
}

const os_device_desc *os_platform_chosen_console(void)
{
  return g_stub_console;
}

const char *os_platform_last_boot_error(void)
{
  return g_stub_last_error;
}

size_t os_platform_last_overlay_error(char *buf, size_t cap)
{
  size_t len;

  if (g_stub_last_overlay_error == NULL)
    {
      if (buf != NULL && cap > 0u)
        {
          buf[0] = '\0';
        }
      return 0u;
    }

  len = strlen(g_stub_last_overlay_error);
  if (buf != NULL && cap > 0u)
    {
      size_t copy_len = len < (cap - 1u) ? len : (cap - 1u);
      if (copy_len > 0u)
        {
          memcpy(buf, g_stub_last_overlay_error, copy_len);
        }
      buf[copy_len] = '\0';
    }

  return len;
}

const os_memory_window *os_platform_memory_windows(uint32_t *out_count)
{
  if (out_count != NULL)
    {
      *out_count = g_stub_boot_window_count;
    }
  return g_stub_boot_windows;
}

const os_memory_topology *os_dma_get_memory_topology(void)
{
  return g_stub_live_topo;
}

static FILE *open_capture_file(const char *path)
{
  FILE *fp = NULL;
#ifdef _WIN32
  if (fopen_s(&fp, path, "w+b") != 0)
    {
      return NULL;
    }
#else
  fp = fopen(path, "w+b");
#endif
  return fp;
}

static int run_captured(int argc, char *const argv[])
{
  char out_path[512];
  char err_path[512];
  FILE *out_fp;
  FILE *err_fp;
  size_t n;
  int rc;

  g_cap_seq++;
  snprintf(out_path, sizeof(out_path), "%s/lsdev_cap_%" PRIu32 "_out.txt",
           LSDEV_TEST_TMPDIR, g_cap_seq);
  snprintf(err_path, sizeof(err_path), "%s/lsdev_cap_%" PRIu32 "_err.txt",
           LSDEV_TEST_TMPDIR, g_cap_seq);

  out_fp = open_capture_file(out_path);
  err_fp = open_capture_file(err_path);
  if (out_fp == NULL || err_fp == NULL)
    {
      if (out_fp != NULL)
        {
          fclose(out_fp);
          remove(out_path);
        }
      if (err_fp != NULL)
        {
          fclose(err_fp);
          remove(err_path);
        }
      return -99;
    }

  g_out_buf[0] = '\0';
  g_err_buf[0] = '\0';
  rc = lsdev_run(argc, argv, out_fp, err_fp);

  rewind(out_fp);
  n = fread(g_out_buf, 1u, sizeof(g_out_buf) - 1u, out_fp);
  g_out_buf[n] = '\0';

  rewind(err_fp);
  n = fread(g_err_buf, 1u, sizeof(g_err_buf) - 1u, err_fp);
  g_err_buf[n] = '\0';

  fclose(out_fp);
  fclose(err_fp);
  remove(out_path);
  remove(err_path);
  return rc;
}

static uint32_t count_substr(const char *haystack, const char *needle)
{
  uint32_t count = 0u;
  size_t nlen = strlen(needle);
  const char *p = haystack;

  while (nlen > 0u && (p = strstr(p, needle)) != NULL)
    {
      count++;
      p += nlen;
    }

  return count;
}

static void setup_default_families(void)
{
  g_families[0].name = "uart";
  g_families[0].family = OS_FAMILY_UART;
  g_families[1].name = "block";
  g_families[1].family = OS_FAMILY_BLOCK;
  g_families[1].posix_bridge_path = stub_block_bridge_path;
  g_families[2].name = "i2c";
  g_families[2].family = OS_FAMILY_I2C;
  g_families[3].name = "mtd";
  g_families[3].family = OS_FAMILY_MTD;

  g_bd.families = g_families;
  g_bd.family_count = 4u;
}

/* T1: Platform not booted (boot_desc == NULL) */
static int test_t1_not_booted(void)
{
  char *a_list[] = { "lsdev" };
  char *a_tree[] = { "lsdev", "tree" };
  char *a_aliases[] = { "lsdev", "aliases" };
  char *a_info[] = { "lsdev", "info" };
  char *a_dev[] = { "lsdev", "uart0" };
  char *a_help1[] = { "lsdev", "-h" };
  char *a_help2[] = { "lsdev", "--help" };
  char *a_help3[] = { "lsdev", "help" };

  reset_stubs();
  g_stub_last_error = NULL;
  TEST_CHECK(run_captured(1, a_list) == 1);
  TEST_CHECK(strstr(g_err_buf, "not booted") != NULL);

  g_stub_last_error = "";
  TEST_CHECK(run_captured(2, a_tree) == 1);
  TEST_CHECK(run_captured(2, a_aliases) == 1);
  TEST_CHECK(run_captured(2, a_info) == 1);

  g_stub_last_error = "dtb signature error";
  TEST_CHECK(run_captured(2, a_dev) == 1);
  TEST_CHECK(strstr(g_err_buf, "dtb signature error") != NULL);

  TEST_CHECK(run_captured(2, a_help1) == 0);
  TEST_CHECK(strstr(g_out_buf, "Exit: 0=ok, 1=runtime/not-found, 2=usage") != NULL);
  TEST_CHECK(run_captured(2, a_help2) == 0);
  TEST_CHECK(run_captured(2, a_help3) == 0);
  return 0;
}

/* T2: Booted with 0 devices / 0 aliases */
static int test_t2_zero_devices_and_aliases(void)
{
  char *a_list[] = { "lsdev" };
  char *a_tree[] = { "lsdev", "tree" };
  char *a_aliases[] = { "lsdev", "aliases" };

  reset_stubs();
  g_stub_boot_desc = &g_bd;
  g_stub_device_count = 0u;

  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, "(no devices)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Total: 0 devices (0 ready, 0 failed, 0 unprobed)") != NULL);

  TEST_CHECK(run_captured(2, a_tree) == 0);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed\n(no devices)\n") != NULL);

  TEST_CHECK(run_captured(2, a_aliases) == 0);
  TEST_CHECK(strstr(g_out_buf, "(no aliases)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Total: 0 aliases (0 bound, 0 unbound)") != NULL);
  return 0;
}

/* T3: Mixed states, OS_FAMILY_NONE, unregistered family fam#99, multi-alias */
static int test_t3_mixed_states_families_aliases(void)
{
  static const os_driver drv = { .name = "test_drv" };
  char *a_list[] = { "lsdev" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_devs[0].name = "sdram0";
  g_devs[0].family = OS_FAMILY_NONE;
  g_devs[0].init_level = OS_INIT_LEVEL_SOC_CORE;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].driver = &drv;

  g_devs[1].name = "uart0";
  g_devs[1].family = OS_FAMILY_UART;
  g_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_devs[1].state = OS_DEVICE_STATE_FAILED;
  g_devs[1].driver = &drv;

  g_devs[2].name = "mystery0";
  g_devs[2].family = (os_family_kind)99u;
  g_devs[2].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_devs[2].state = OS_DEVICE_STATE_UNPROBED;
  g_devs[2].driver = NULL;

  g_stub_device_count = 3u;

  g_aliases[0].alias = "a";
  g_aliases[0].family = OS_FAMILY_NONE;
  g_aliases[0].optional = true;
  g_aliases[0].target = &g_devs[0];

  g_aliases[1].alias = "b";
  g_aliases[1].family = OS_FAMILY_NONE;
  g_aliases[1].optional = false;
  g_aliases[1].target = &g_devs[0];

  g_bd.aliases = g_aliases;
  g_bd.alias_count = 2u;

  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/sdram0") != NULL);
  TEST_CHECK(strstr(g_out_buf, "none") != NULL);
  TEST_CHECK(strstr(g_out_buf, "alias=a,b") != NULL);
  TEST_CHECK(strstr(g_out_buf, "FAILED") != NULL);
  TEST_CHECK(strstr(g_out_buf, "fam#99") != NULL);
  TEST_CHECK(strstr(g_out_buf, "UNPROBED") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Total: 3 devices (1 ready, 1 failed, 1 unprobed)") != NULL);
  return 0;
}

/* T4: Console ready/not-ready, bridged block, raw block, dual-bridged comma join */
static int test_t4_posix_bridges(void)
{
  char *a_list[] = { "lsdev" };
  char *a_dual[] = { "lsdev", "dual0" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_devs[0].name = "uart0";
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;

  g_devs[1].name = "sd0";
  g_devs[1].family = OS_FAMILY_BLOCK;
  g_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_devs[1].state = OS_DEVICE_STATE_READY;

  g_devs[2].name = "emmc0";
  g_devs[2].family = OS_FAMILY_BLOCK;
  g_devs[2].init_level = OS_INIT_LEVEL_BUS;
  g_devs[2].state = OS_DEVICE_STATE_READY;

  g_devs[3].name = "dual0";
  g_devs[3].family = OS_FAMILY_BLOCK;
  g_devs[3].init_level = OS_INIT_LEVEL_BUS;
  g_devs[3].state = OS_DEVICE_STATE_READY;

  g_stub_device_count = 4u;
  g_stub_console = &g_devs[0];

  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, "-> /dev/console") != NULL);
  TEST_CHECK(strstr(g_out_buf, "-> /dev/sd0") != NULL);
  TEST_CHECK(strstr(g_out_buf, "emmc0") != NULL);
  /* Verify raw block emmc0 line has no "->" */
  {
    const char *line = strstr(g_out_buf, "/dev/typed/emmc0");
    const char *nl;
    const char *arrow;
    TEST_CHECK(line != NULL);
    nl = strchr(line, '\n');
    arrow = strstr(line, "->");
    TEST_CHECK(nl != NULL);
    TEST_CHECK(arrow == NULL || arrow > nl);
  }

  /* Non-ready console */
  g_devs[0].state = OS_DEVICE_STATE_FAILED;
  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, "console(not-ready)") != NULL);

  /* Dual bridge: console + posix_bridge_path -> comma join in detail */
  g_stub_console = &g_devs[3];
  TEST_CHECK(run_captured(2, a_dual) == 0);
  TEST_CHECK(strstr(g_out_buf, "POSIX         : /dev/console, /dev/dual0\n") != NULL);
  return 0;
}

/* T5: lsdev aliases including OS_FAMILY_NONE & NULL table guard */
static int test_t5_aliases(void)
{
  char *a_aliases[] = { "lsdev", "aliases" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_devs[0].name = "uart0";
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].state = OS_DEVICE_STATE_READY;

  g_devs[1].name = "sdram0";
  g_devs[1].family = OS_FAMILY_NONE;
  g_devs[1].state = OS_DEVICE_STATE_READY;
  g_stub_device_count = 2u;

  g_aliases[0].alias = "debug";
  g_aliases[0].family = OS_FAMILY_UART;
  g_aliases[0].optional = false;
  g_aliases[0].target = &g_devs[0];

  g_aliases[1].alias = "sdram";
  g_aliases[1].family = OS_FAMILY_NONE;
  g_aliases[1].optional = true;
  g_aliases[1].target = &g_devs[1];

  g_aliases[2].alias = "storage";
  g_aliases[2].family = OS_FAMILY_MTD;
  g_aliases[2].optional = true;
  g_aliases[2].target = NULL;

  g_bd.aliases = g_aliases;
  g_bd.alias_count = 3u;

  TEST_CHECK(run_captured(2, a_aliases) == 0);
  TEST_CHECK(strstr(g_out_buf, "required") != NULL);
  TEST_CHECK(strstr(g_out_buf, "optional") != NULL);
  TEST_CHECK(strstr(g_out_buf, "none") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(unbound)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Total: 3 aliases (2 bound, 1 unbound)") != NULL);

  /* NULL table with non-zero count must print (table unavailable) */
  g_bd.aliases = NULL;
  g_bd.alias_count = 3u;
  TEST_CHECK(run_captured(2, a_aliases) == 0);
  TEST_CHECK(strstr(g_out_buf, "(table unavailable)") != NULL);
  return 0;
}

/* T6: lsdev info: clocks, flags, fingerprint, live vs boot windows, sizes, rwx */
static int test_t6_info(void)
{
  char *a_info[] = { "lsdev", "info" };
  uint32_t i;

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;
  g_stub_boot_flags = (uint32_t)OS_BOOT_FLAG_FALLBACK_DTB |
                      (uint32_t)OS_BOOT_FLAG_FINGERPRINT_MISMATCH;
  for (i = 0u; i < OS_DTB_FINGERPRINT_BYTES; i++)
    {
      g_bd.expected_fingerprint[i] = (uint8_t)i;
    }

  /* 1) Exact MHz + live topology with 8 windows covering all rwx & size units */
  g_stub_clock_hz = UINT64_C(480000000);
  g_windows[0] = (os_memory_window){
    "W0", 0x10000000u, 0x10000000u, 0u, 0u, 0u, OS_CACHE_POLICY_NONE, 0u
  };
  g_windows[1] = (os_memory_window){
    "W1", 0x20000000u, 0x20000000u, 512u, 1u, 1u, OS_CACHE_POLICY_WRITE_THROUGH, 16u
  };
  g_windows[2] = (os_memory_window){
    "W2", 0x24000000u, 0x24000000u, 128u * 1024u, 2u, 2u, OS_CACHE_POLICY_WRITE_BACK, 32u
  };
  g_windows[3] = (os_memory_window){
    "W3", 0x30000000u, 0x30000000u, 32u * 1024u * 1024u, 3u, 3u, 99u, 64u
  };
  g_windows[4] = (os_memory_window){
    "W4", 0x40000000u, 0x40000000u, (size_t)(UINT64_C(1) << 30), 4u, 4u, OS_CACHE_POLICY_NONE, 0u
  };
  g_windows[5] = (os_memory_window){
    "W5", 0x50000000u, 0x50000000u, 4096u, 5u, 5u, OS_CACHE_POLICY_NONE, 0u
  };
  g_windows[6] = (os_memory_window){
    "W6", 0x60000000u, 0x60000000u, 4096u, 6u, 6u, OS_CACHE_POLICY_NONE, 0u
  };
  g_windows[7] = (os_memory_window){
    "W7", 0x70000000u, 0x70000000u, 4096u, 7u, 7u, OS_CACHE_POLICY_WRITE_BACK, 32u
  };
  g_topo.windows = g_windows;
  g_topo.window_count = 8u;
  g_stub_live_topo = &g_topo;

  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf, "480000000 Hz (480 MHz)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "fallback (embedded default) [fingerprint-mismatch]") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Memory windows (live, 8):") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(0 B)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(512 B)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(128 KiB)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(32 MiB)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(1 GiB)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "---   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "r--   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "-w-   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "rw-   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "--x   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "r-x   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "-wx   ") != NULL);
  TEST_CHECK(strstr(g_out_buf, "rwx   ") != NULL);

  /* 2) Live topology with 0 windows must NOT silently fall back to boot */
  g_stub_clock_hz = UINT64_C(125000);
  g_topo.window_count = 0u;
  g_stub_boot_windows = g_windows;
  g_stub_boot_window_count = 2u;
  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf, "125000 Hz (125 kHz)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Memory windows (live, 0):\n  (none)\n") != NULL);

  /* 3) Non-round Hz + topo == NULL falls back to boot + NULL windows guard */
  g_stub_clock_hz = UINT64_C(123456);
  g_stub_live_topo = NULL;
  g_stub_boot_windows = NULL;
  g_stub_boot_window_count = 3u;
  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf, "123456 Hz\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Memory windows (boot, 3):\n  (table unavailable)\n") != NULL);
  return 0;
}

/* T7: lsdev <target> lookups, FAILED/UNPROBED exit 0, global error, edge labels */
static int test_t7_detail_and_edge_labels(void)
{
  static const os_provider prov_ok = { .symbol = "soc_rcc", .kind = OS_RESOURCE_CLOCK };
  static const os_provider prov_empty = { .symbol = "", .kind = OS_RESOURCE_IRQ };
  char *a_name[] = { "lsdev", "sensor0" };
  char *a_alias[] = { "lsdev", "sens" };
  char *a_path[] = { "lsdev", "/dev/typed/sensor0" };
  char *a_disambig[] = { "lsdev", "--", "tree" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_resources[0].kind = OS_RESOURCE_CLOCK;
  g_resources[0].provider = &prov_ok;
  g_resources[0].config_size = 16u;
  g_resources[1].kind = OS_RESOURCE_IRQ;
  g_resources[1].provider = &prov_empty;
  g_resources[1].config_size = 8u;
  g_resources[2].kind = OS_RESOURCE_PIN;
  g_resources[2].provider = NULL;
  g_resources[2].config_size = 12u;

  g_devs[0].name = "sensor0";
  g_devs[0].compatible = NULL;
  g_devs[0].family = OS_FAMILY_I2C;
  g_devs[0].init_level = (os_init_level)25u;
  g_devs[0].state = OS_DEVICE_STATE_FAILED;
  g_devs[0].driver = NULL;
  g_devs[0].resources = g_resources;
  g_devs[0].resource_count = 3u;

  g_devs[1].name = "tree";
  g_devs[1].compatible = "vendor,tree-dev";
  g_devs[1].family = OS_FAMILY_UART;
  g_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_devs[1].state = OS_DEVICE_STATE_UNPROBED;

  g_stub_device_count = 2u;

  g_aliases[0].alias = "sens";
  g_aliases[0].family = OS_FAMILY_I2C;
  g_aliases[0].optional = true;
  g_aliases[0].target = &g_devs[0];
  g_bd.aliases = g_aliases;
  g_bd.alias_count = 1u;

  /* Empty global error -> no Last boot err line */
  g_stub_last_error = "";
  TEST_CHECK(run_captured(2, a_name) == 0);
  TEST_CHECK(strstr(g_out_buf, "Compatible    : (none)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Stage         : 25 (unknown)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Driver        : (none)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "provider=soc_rcc") != NULL);
  TEST_CHECK(strstr(g_out_buf, "provider=?") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Last boot err") == NULL);

  /* Non-empty global error on FAILED via alias & full path */
  g_stub_last_error = "required alias 'debug' target device failed to probe";
  TEST_CHECK(run_captured(2, a_alias) == 0);
  TEST_CHECK(strstr(g_out_buf,
      "Last boot err : required alias 'debug' target device failed to probe (global)\n") != NULL);

  TEST_CHECK(run_captured(2, a_path) == 0);
  TEST_CHECK(strstr(g_out_buf, "Path          : /dev/typed/sensor0\n") != NULL);

  /* Disambiguated reserved subcommand name via -- tree (UNPROBED -> exit 0) */
  TEST_CHECK(run_captured(3, a_disambig) == 0);
  TEST_CHECK(strstr(g_out_buf, "Path          : /dev/typed/tree\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "State         : UNPROBED\n") != NULL);
  return 0;
}

/* T8: Unbound alias (must not fall through to same-named device) & missing target */
static int test_t8_detail_failures(void)
{
  char *a_unbound[] = { "lsdev", "shadow" };
  char *a_missing[] = { "lsdev", "nope" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  /* Physical device named 'shadow' exists, but alias 'shadow' is unbound */
  g_devs[0].name = "shadow";
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_stub_device_count = 1u;

  g_aliases[0].alias = "shadow";
  g_aliases[0].family = OS_FAMILY_MTD;
  g_aliases[0].optional = true;
  g_aliases[0].target = NULL;
  g_bd.aliases = g_aliases;
  g_bd.alias_count = 1u;

  TEST_CHECK(run_captured(2, a_unbound) == 1);
  TEST_CHECK(strstr(g_err_buf, "alias 'shadow'") != NULL);
  TEST_CHECK(strstr(g_err_buf, "is unbound") != NULL);

  TEST_CHECK(run_captured(2, a_missing) == 1);
  TEST_CHECK(strstr(g_err_buf, "device 'nope' not found") != NULL);
  return 0;
}

/* T9: Dangling/out-of-table parent sentinel (unmapped address under ASan) */
static int test_t9_orphan_dangling_parent(void)
{
  const os_device_desc *sentinel = (const os_device_desc *)(uintptr_t)0xdeadbee0u;
  char *a_list[] = { "lsdev" };
  char *a_tree[] = { "lsdev", "tree" };
  char *a_detail[] = { "lsdev", "stray0" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_devs[0].name = "stray0";
  g_devs[0].family = OS_FAMILY_I2C;
  g_devs[0].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].parent = sentinel;
  g_stub_device_count = 1u;

  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, "?") != NULL);
  TEST_CHECK(strstr(g_out_buf, "[orphan]") != NULL);

  TEST_CHECK(run_captured(2, a_tree) == 0);
  TEST_CHECK(strstr(g_out_buf, "[orphan parent=0xdeadbee0]") != NULL);

  TEST_CHECK(run_captured(2, a_detail) == 0);
  TEST_CHECK(strstr(g_out_buf, "Parent        : (orphan 0xdeadbee0)\n") != NULL);
  return 0;
}

/* T10: Tree cycle detection (self-loop A->A and tailed 2-cycle C->A<->B) */
static int test_t10_tree_cycles(void)
{
  char *a_tree[] = { "lsdev", "tree" };

  /* Case A: self-loop A -> A */
  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_devs[0].name = "A";
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].parent = &g_devs[0];
  g_stub_device_count = 1u;

  TEST_CHECK(run_captured(2, a_tree) == 0);
  TEST_CHECK(count_substr(g_out_buf, "A (uart, READY, stage=30)") == 1u);
  TEST_CHECK(strstr(g_out_buf, "[cycle]") != NULL);
  TEST_CHECK(strstr(g_out_buf, "A [cycle -> A]") != NULL);

  /* Case B: tailed 2-cycle C -> A <-> B */
  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  g_devs[0].name = "A";
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].parent = &g_devs[1];

  g_devs[1].name = "B";
  g_devs[1].family = OS_FAMILY_I2C;
  g_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_devs[1].state = OS_DEVICE_STATE_READY;
  g_devs[1].parent = &g_devs[0];

  g_devs[2].name = "C";
  g_devs[2].family = OS_FAMILY_BLOCK;
  g_devs[2].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_devs[2].state = OS_DEVICE_STATE_READY;
  g_devs[2].parent = &g_devs[0];

  g_stub_device_count = 3u;

  TEST_CHECK(run_captured(2, a_tree) == 0);
  TEST_CHECK(count_substr(g_out_buf, "A (uart, READY, stage=30)") == 1u);
  TEST_CHECK(count_substr(g_out_buf, "B (i2c, READY, stage=30)") == 1u);
  TEST_CHECK(count_substr(g_out_buf, "C (block, READY, stage=40)") == 1u);
  TEST_CHECK(strstr(g_out_buf, "A [cycle -> A]") != NULL);
  return 0;
}

/* T11: Tree max depth 16 truncation on a 20-level chain */
static int test_t11_tree_max_depth(void)
{
  static const char *const k_names[20] = {
    "n00", "n01", "n02", "n03", "n04", "n05", "n06", "n07", "n08", "n09",
    "n10", "n11", "n12", "n13", "n14", "n15", "n16", "n17", "n18", "n19"
  };
  char *a_tree[] = { "lsdev", "tree" };
  uint32_t i;

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;

  for (i = 0u; i < 20u; i++)
    {
      g_devs[i].name = k_names[i];
      g_devs[i].family = OS_FAMILY_NONE;
      g_devs[i].init_level = OS_INIT_LEVEL_BUS;
      g_devs[i].state = OS_DEVICE_STATE_READY;
      g_devs[i].parent = (i == 0u) ? NULL : &g_devs[i - 1u];
    }
  g_stub_device_count = 20u;

  TEST_CHECK(run_captured(2, a_tree) == 0);
  TEST_CHECK(strstr(g_out_buf, "n15 (") != NULL);
  TEST_CHECK(strstr(g_out_buf, "n16 (") == NULL);
  TEST_CHECK(strstr(g_out_buf, "`-- ... (max depth 16 reached)\n") != NULL);
  return 0;
}

/* T12: Long 120-byte name zero truncation + NULL fields + unknown resource kind */
static int test_t12_long_name_and_null_fields(void)
{
  char *a_list[] = { "lsdev" };
  char *a_long[2];
  char *a_resnull[] = { "lsdev", "resnull" };

  reset_stubs();
  setup_default_families();
  g_stub_boot_desc = &g_bd;
  g_stub_last_error = NULL;
  g_bd.aliases = NULL;
  g_bd.alias_count = 2u;

  memset(g_long_name, 'x', 120u);
  g_long_name[120] = '\0';

  g_resources[0].kind = (os_resource_kind)9u;
  g_resources[0].provider = NULL;
  g_resources[0].config_size = 4u;

  g_devs[0].name = g_long_name;
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;
  g_devs[0].resources = g_resources;
  g_devs[0].resource_count = 1u;

  g_devs[1].name = "resnull";
  g_devs[1].family = OS_FAMILY_NONE;
  g_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_devs[1].state = OS_DEVICE_STATE_READY;
  g_devs[1].resources = NULL;
  g_devs[1].resource_count = 3u;

  g_devs[2].name = NULL;
  g_devs[2].family = OS_FAMILY_NONE;
  g_devs[2].init_level = OS_INIT_LEVEL_BUS;
  g_devs[2].state = OS_DEVICE_STATE_READY;

  g_stub_device_count = 3u;

  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, g_long_name) != NULL);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/?") != NULL);

  a_long[0] = "lsdev";
  a_long[1] = g_long_name;
  TEST_CHECK(run_captured(2, a_long) == 0);
  TEST_CHECK(strstr(g_out_buf, g_long_name) != NULL);
  TEST_CHECK(strstr(g_out_buf, "other=1") != NULL);
  TEST_CHECK(strstr(g_out_buf, "kind#9") != NULL);

  TEST_CHECK(run_captured(2, a_resnull) == 0);
  TEST_CHECK(strstr(g_out_buf, "Resources     : 3 (table unavailable)\n") != NULL);
  return 0;
}

/* T13: Usage, invalid options, NULL stream/argv/argc guards, fixed 'lsdev' prefix */
static int test_t13_usage_and_null_guards(void)
{
  char *a_valid[] = { "weird_prog" };
  char *a_null_elem[] = { "weird_prog", NULL };
  char *a_dash[] = { "weird_prog", "-" };
  char *a_badopt1[] = { "weird_prog", "-z" };
  char *a_badopt2[] = { "weird_prog", "--bad" };
  char *a_help_extra[] = { "weird_prog", "-h", "x" };
  char *a_tree_extra[] = { "weird_prog", "tree", "extra" };
  char *a_empty[] = { "weird_prog", "" };
  char *a_ddash[] = { "weird_prog", "--" };
  char *a_ddash_extra[] = { "weird_prog", "--", "a", "b" };
  char *a_badpath1[] = { "weird_prog", "/dev/sd0" };
  char *a_badpath2[] = { "weird_prog", "/dev/typed/" };
  char *a_badpath3[] = { "weird_prog", "/dev/typed/a/b" };

  reset_stubs();
  g_stub_boot_desc = &g_bd;

  TEST_CHECK(lsdev_run(1, a_valid, NULL, stderr) == 2);
  TEST_CHECK(lsdev_run(1, a_valid, stdout, NULL) == 2);
  TEST_CHECK(lsdev_run(0, a_valid, stdout, stderr) == 2);
  TEST_CHECK(lsdev_run(-1, a_valid, stdout, stderr) == 2);
  TEST_CHECK(lsdev_run(1, NULL, stdout, stderr) == 2);

  TEST_CHECK(run_captured(2, a_null_elem) == 2);
  TEST_CHECK(strstr(g_err_buf, "lsdev:") != NULL);
  TEST_CHECK(strstr(g_err_buf, "weird_prog") == NULL);

  TEST_CHECK(run_captured(2, a_dash) == 2);
  TEST_CHECK(strstr(g_err_buf, "lsdev:") != NULL);
  TEST_CHECK(strstr(g_err_buf, "weird_prog") == NULL);

  TEST_CHECK(run_captured(2, a_badopt1) == 2);
  TEST_CHECK(run_captured(2, a_badopt2) == 2);
  TEST_CHECK(run_captured(3, a_help_extra) == 2);
  TEST_CHECK(run_captured(3, a_tree_extra) == 2);
  TEST_CHECK(run_captured(2, a_empty) == 2);
  TEST_CHECK(run_captured(2, a_ddash) == 2);
  TEST_CHECK(run_captured(4, a_ddash_extra) == 2);
  TEST_CHECK(run_captured(2, a_badpath1) == 2);
  TEST_CHECK(run_captured(2, a_badpath2) == 2);
  TEST_CHECK(run_captured(2, a_badpath3) == 2);
  return 0;
}

/* T14: Runtime overlay devices, rebound & net-new aliases, OVERLAY_APPLIED flag */
static int test_t14_runtime_overlay(void)
{
  static const os_driver drv_spi = { .name = "stm32h7_spi_driver" };
  static const os_driver drv_mtd = { .name = "w25qxx_driver" };
  static const os_driver drv_gpio = { .name = "stm32h7_gpio_driver" };
  char *a_list[] = { "lsdev" };
  char *a_tree[] = { "lsdev", "tree" };
  char *a_aliases[] = { "lsdev", "aliases" };
  char *a_info[] = { "lsdev", "info" };
  char *a_user_led[] = { "lsdev", "user_led" };
  char *a_storage[] = { "lsdev", "storage" };
  char *a_spi1[] = { "lsdev", "spi1" };
  char *a_bad[] = { "lsdev", "bad_alias" };

  reset_stubs();
  setup_default_families();
  g_families[4].name = "spi";
  g_families[4].family = OS_FAMILY_SPI;
  g_bd.family_count = 5u;
  g_stub_boot_desc = &g_bd;

  /* Base motherboard devices */
  g_devs[0].name = "uart0";
  g_devs[0].family = OS_FAMILY_UART;
  g_devs[0].init_level = OS_INIT_LEVEL_BUS;
  g_devs[0].state = OS_DEVICE_STATE_READY;

  g_devs[1].name = "spi1";
  g_devs[1].family = OS_FAMILY_SPI;
  g_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_devs[1].state = OS_DEVICE_STATE_READY;
  g_devs[1].driver = &drv_spi;

  g_stub_device_count = 2u;
  g_stub_console = &g_devs[0];

  /* Overlay devices (separate discontiguous array) */
  g_ov_devs[0].name = "ext_flash";
  g_ov_devs[0].compatible = "winbond,w25qxx";
  g_ov_devs[0].family = OS_FAMILY_MTD;
  g_ov_devs[0].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_ov_devs[0].state = OS_DEVICE_STATE_READY;
  g_ov_devs[0].parent = &g_devs[1];
  g_ov_devs[0].driver = &drv_mtd;

  g_ov_devs[1].name = "led_user";
  g_ov_devs[1].compatible = "st,stm32h7-gpio";
  g_ov_devs[1].family = OS_FAMILY_NONE;
  g_ov_devs[1].init_level = OS_INIT_LEVEL_BUS;
  g_ov_devs[1].state = OS_DEVICE_STATE_READY;
  g_ov_devs[1].driver = &drv_gpio;

  g_ov_devs[2].name = "bad_sensor";
  g_ov_devs[2].compatible = "vendor,bad-i2c";
  g_ov_devs[2].family = OS_FAMILY_I2C;
  g_ov_devs[2].init_level = OS_INIT_LEVEL_EXTERNAL;
  g_ov_devs[2].state = OS_DEVICE_STATE_FAILED;

  g_stub_ov_device_count = 3u;

  /* Base aliases: required + optional newly bound to overlay + still unbound */
  g_aliases[0].alias = "debug";
  g_aliases[0].family = OS_FAMILY_UART;
  g_aliases[0].optional = false;
  g_aliases[0].target = &g_devs[0];

  g_aliases[1].alias = "storage";
  g_aliases[1].family = OS_FAMILY_MTD;
  g_aliases[1].optional = true;
  g_aliases[1].target = &g_ov_devs[0];

  g_aliases[2].alias = "unused_opt";
  g_aliases[2].family = OS_FAMILY_I2C;
  g_aliases[2].optional = true;
  g_aliases[2].target = NULL;

  g_bd.aliases = g_aliases;
  g_bd.alias_count = 3u;

  /* Net-new overlay aliases */
  g_ov_aliases[0].alias = "user_led";
  g_ov_aliases[0].family = OS_FAMILY_NONE;
  g_ov_aliases[0].optional = true;
  g_ov_aliases[0].target = &g_ov_devs[1];
  g_ov_aliases[0].compatible = "st,stm32h7-gpio";

  g_ov_aliases[1].alias = "bad_alias";
  g_ov_aliases[1].family = OS_FAMILY_I2C;
  g_ov_aliases[1].optional = true;
  g_ov_aliases[1].target = &g_ov_devs[2];

  g_stub_ov_alias_count = 2u;
  g_stub_boot_flags = (uint32_t)OS_BOOT_FLAG_OVERLAY_APPLIED;
  g_stub_last_overlay_error =
    "overlay probe failed on 'bad_sensor' (code=12, domain=18)";

  /* 1) Tabular list shows base + overlay devices and both alias categories */
  TEST_CHECK(run_captured(1, a_list) == 0);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/ext_flash") != NULL);
  TEST_CHECK(strstr(g_out_buf, "alias=storage") != NULL);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/led_user") != NULL);
  TEST_CHECK(strstr(g_out_buf, "alias=user_led") != NULL);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/bad_sensor") != NULL);
  TEST_CHECK(strstr(g_out_buf, "alias=bad_alias") != NULL);
  TEST_CHECK(strstr(g_out_buf, "[orphan]") == NULL);
  TEST_CHECK(strstr(g_out_buf,
      "Total: 5 devices (4 ready, 1 failed, 0 unprobed)") != NULL);

  /* 2) Tree properly nests overlay child under base parent without [orphan] */
  TEST_CHECK(run_captured(2, a_tree) == 0);
  TEST_CHECK(strstr(g_out_buf, "spi1 (spi, READY, stage=30)") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "`-- ext_flash (mtd, READY, stage=40) alias=storage") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "led_user (none, READY, stage=30) alias=user_led") != NULL);
  TEST_CHECK(strstr(g_out_buf, "[orphan") == NULL);

  /* 3) Aliases view spans base + overlay tables */
  TEST_CHECK(run_captured(2, a_aliases) == 0);
  TEST_CHECK(strstr(g_out_buf, "storage") != NULL);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/ext_flash") != NULL);
  TEST_CHECK(strstr(g_out_buf, "user_led") != NULL);
  TEST_CHECK(strstr(g_out_buf, "/dev/typed/led_user") != NULL);
  TEST_CHECK(strstr(g_out_buf, "bad_alias") != NULL);
  TEST_CHECK(strstr(g_out_buf, "(unbound)") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Total: 5 aliases (4 bound, 1 unbound)") != NULL);

  /* 4) Info surfaces OVERLAY_APPLIED flag, unified totals, and last overlay err */
  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf,
      "DTB source      : external flash [OVERLAY_APPLIED] (flags=0x00000004)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "Devices         : 5 (ready=4, failed=1, unprobed=0)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "Aliases         : 5 (bound=4, unbound=1)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "Last overlay err: overlay probe failed on 'bad_sensor' (code=12, domain=18)\n") != NULL);

  /* Combined fallback + fingerprint-mismatch + OVERLAY_APPLIED flags */
  g_stub_boot_flags = (uint32_t)OS_BOOT_FLAG_FALLBACK_DTB |
                      (uint32_t)OS_BOOT_FLAG_FINGERPRINT_MISMATCH |
                      (uint32_t)OS_BOOT_FLAG_OVERLAY_APPLIED;
  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf,
      "fallback (embedded default) [fingerprint-mismatch] [OVERLAY_APPLIED] (flags=0x00000007)\n") != NULL);

  /* 5) Detail lookups by net-new overlay alias, rebound base alias, and parent */
  TEST_CHECK(run_captured(2, a_user_led) == 0);
  TEST_CHECK(strstr(g_out_buf, "Path          : /dev/typed/led_user\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Aliases       : user_led (optional)\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Overlay err") == NULL);

  TEST_CHECK(run_captured(2, a_storage) == 0);
  TEST_CHECK(strstr(g_out_buf, "Path          : /dev/typed/ext_flash\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Parent        : /dev/typed/spi1\n") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Aliases       : storage (optional)\n") != NULL);

  TEST_CHECK(run_captured(2, a_spi1) == 0);
  TEST_CHECK(strstr(g_out_buf, "Children      : ext_flash\n") != NULL);

  TEST_CHECK(run_captured(2, a_bad) == 0);
  TEST_CHECK(strstr(g_out_buf, "State         : FAILED\n") != NULL);
  TEST_CHECK(strstr(g_out_buf,
      "Overlay err   : overlay probe failed on 'bad_sensor' (code=12, domain=18) (global)\n") != NULL);

  /* 6) When overlay flag and error are clear, neither token appears */
  g_stub_boot_flags = OS_BOOT_FLAG_NONE;
  g_stub_last_overlay_error = "";
  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf, "OVERLAY_APPLIED") == NULL);
  TEST_CHECK(strstr(g_out_buf, "Last overlay err") == NULL);

  /* 7) Zero base aliases (NULL base table) + net-new overlay aliases must work */
  g_bd.aliases = NULL;
  g_bd.alias_count = 0u;
  TEST_CHECK(run_captured(2, a_aliases) == 0);
  TEST_CHECK(strstr(g_out_buf, "(table unavailable)") == NULL);
  TEST_CHECK(strstr(g_out_buf, "user_led") != NULL);
  TEST_CHECK(strstr(g_out_buf, "Total: 2 aliases (2 bound, 0 unbound)") != NULL);

  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf, "Aliases         : 2 (bound=2, unbound=0)\n") != NULL);

  /* 8) Non-zero base alias_count with NULL base table -> (table unavailable) in info & detail */
  g_bd.aliases = NULL;
  g_bd.alias_count = 2u;
  g_stub_ov_alias_count = 0u;
  TEST_CHECK(run_captured(2, a_info) == 0);
  TEST_CHECK(strstr(g_out_buf, "Aliases         : 2 (table unavailable)\n") != NULL);
  TEST_CHECK(run_captured(2, a_spi1) == 0);
  TEST_CHECK(strstr(g_out_buf, "Aliases       : (table unavailable)\n") != NULL);
  return 0;
}

int main(void)
{
  if (test_t1_not_booted() != 0 ||
      test_t2_zero_devices_and_aliases() != 0 ||
      test_t3_mixed_states_families_aliases() != 0 ||
      test_t4_posix_bridges() != 0 ||
      test_t5_aliases() != 0 ||
      test_t6_info() != 0 ||
      test_t7_detail_and_edge_labels() != 0 ||
      test_t8_detail_failures() != 0 ||
      test_t9_orphan_dangling_parent() != 0 ||
      test_t10_tree_cycles() != 0 ||
      test_t11_tree_max_depth() != 0 ||
      test_t12_long_name_and_null_fields() != 0 ||
      test_t13_usage_and_null_guards() != 0 ||
      test_t14_runtime_overlay() != 0)
    {
      return 1;
    }

  printf("typed_lsdev: PASS (T1-T14)\n");
  return 0;
}
