// SAVE/LOAD: 64 slots in QSPI flash, internal LIST format (spec Rev.0.3).
//
// Layout: the top 4MiB of flash is reserved for program storage so the
// slot count can grow later without moving existing slots.  Each slot is
// 20KiB: a 4KiB header sector followed by 16KiB of LIST data.
// Header (first 256B page): magic "FJAM", version, size, CRC32 of data.
// The header page is programmed last, after the data.
#ifndef __FLASHSTORAGE_H__
#define __FLASHSTORAGE_H__

#define FRESH_FLASH_RESERVE (4 * 1024 * 1024)
#define FRESH_SLOT_SIZE (20 * 1024)
#define FRESH_SLOT_DATA_OFFSET FLASH_SECTOR_SIZE
#define FRESH_N_SLOTS 64

static uint32_t fresh_slot_offset(int n) {
  return (PICO_FLASH_SIZE_BYTES - FRESH_FLASH_RESERVE) +
         (uint32_t)n * FRESH_SLOT_SIZE;
}
static const uint8_t* fresh_flash_ptr(uint32_t offset) {
  return (const uint8_t*)(XIP_BASE + offset);
}

static uint32_t fresh_crc32(const uint8_t* p, int len) {
  uint32_t crc = 0xFFFFFFFFu;
  for (int i = 0; i < len; i++) {
    crc ^= p[i];
    for (int k = 0; k < 8; k++) {
      crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1));
    }
  }
  return crc ^ 0xFFFFFFFFu;
}

void flash_init() {}

INLINE int IJB_file() {
  return _g.lastfile;
}

// Returns program size if the slot is valid, else -1.
static int fresh_slot_size(int n) {
  if (n < 0 || n >= FRESH_N_SLOTS) {
    return -1;
  }
  const uint8_t* h = fresh_flash_ptr(fresh_slot_offset(n));
  if (h[0] != 'F' || h[1] != 'J' || h[2] != 'A' || h[3] != 'M') {
    return -1;
  }
  int size = h[6] | (h[7] << 8);
  if (size < 0 || size > IJB_LIST_CAPACITY) {
    return -1;
  }
  uint32_t crc = (uint32_t)h[8] | ((uint32_t)h[9] << 8) |
                 ((uint32_t)h[10] << 16) | ((uint32_t)h[11] << 24);
  const uint8_t* data = h + FRESH_SLOT_DATA_OFFSET;
  if (fresh_crc32(data, size) != crc) {
    return -1;
  }
  return size;
}

static int IJB_save(int n, uint8* list, int size) { // 0:ok, 1:err
  if (n < 0 || n >= FRESH_N_SLOTS || size < 0 || size > IJB_LIST_CAPACITY) {
    return 1;
  }
  _g.lastfile = n;
  uint32_t offset = fresh_slot_offset(n);
  static uint8_t page[FLASH_PAGE_SIZE];
  uint32_t save = save_and_disable_interrupts();
  flash_range_erase(offset, FRESH_SLOT_SIZE);
  for (int done = 0; done < size; done += FLASH_PAGE_SIZE) {
    int chunk = size - done;
    if (chunk > FLASH_PAGE_SIZE) chunk = FLASH_PAGE_SIZE;
    memset(page, 0xFF, sizeof(page));
    memcpy(page, list + done, chunk);
    flash_range_program(offset + FRESH_SLOT_DATA_OFFSET + done, page,
                        FLASH_PAGE_SIZE);
  }
  memset(page, 0xFF, sizeof(page));
  page[0] = 'F'; page[1] = 'J'; page[2] = 'A'; page[3] = 'M';
  page[4] = 1; // format version
  page[5] = 0;
  page[6] = size & 0xFF;
  page[7] = (size >> 8) & 0xFF;
  uint32_t crc = fresh_crc32(list, size);
  page[8] = crc & 0xFF;
  page[9] = (crc >> 8) & 0xFF;
  page[10] = (crc >> 16) & 0xFF;
  page[11] = (crc >> 24) & 0xFF;
  flash_range_program(offset, page, FLASH_PAGE_SIZE);
  restore_interrupts(save);
  return 0;
}

static int IJB_load(int n, uint8* list, int sizelimit, int init) {
  int size = fresh_slot_size(n);
  if (size < 0) {
    if (sizelimit >= 2) {
      list[0] = list[1] = 0;
    }
    return -1;
  }
  if (init) {
    _g.lastfile = n;
  }
  const uint8_t* data =
      fresh_flash_ptr(fresh_slot_offset(n) + FRESH_SLOT_DATA_OFFSET);
  int copy = size < sizelimit ? size : sizelimit;
  memcpy(list, data, copy);
  for (int i = copy; i < sizelimit; i++) {
    list[i] = 0;
  }
  // FILES expects a full buffer when a program exists.
  return sizelimit;
}

// @ARUN check for slot 0 (first line starts with "@ARUN").
static int fresh_arun_check() {
  if (fresh_slot_size(0) < 8) {
    return 0;
  }
  const uint8_t* data =
      fresh_flash_ptr(fresh_slot_offset(0) + FRESH_SLOT_DATA_OFFSET);
  return memcmp(data + 3, "@ARUN", 5) == 0;
}

#endif
