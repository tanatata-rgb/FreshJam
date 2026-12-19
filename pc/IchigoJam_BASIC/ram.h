// Copyright 2014-2024 the IchigoJam authors. All rights reserved. MIT license.

// IchigoJam RAM
#ifndef __RAM_H__
#define __RAM_H__

#define SIZE_PCG 32
#define N_LINEBUF 200 // もうちょっと増やしてもいいかも? 32x7 = 224 - 行番号の長さ最小2、222? あと22byte? // 1.2b32 200->202 bugfixついでに

//#define SIZE_ROM_PATTERN ((256 - 32) * 8) // 0x700

// サイズ変更したら、lpc1114.ld を変更すること!

#define SIZE_RAM_PCG (SIZE_PCG * 8) // 0x100, #700-#7FF
#define SIZE_RAM_VAR ((102 + 26) * 2) // 0x100, #800-#8FF (first 204 bytes are an alias window)
#define SIZE_RAM_VRAM (32 * 24) // 0x300, #900-#BFF
#define SIZE_RAM_VAR2 (256 * 2) // 0x200, #C00-#DFF (alias window)
#define SIZE_RAM_LIST (16384 + 2) // #E00-#4DFF plus the 2-byte list terminator at #4E00
#define SIZE_RAM_ARRAY (5120 * 2) // 0x2800, #5000-#77FF
#define SIZE_RAM_WORK 2048 // 0x800, #7800-#7FFF (provisional user work area)
//#define SIZE_RAM_KEYBUF 32 // 1.1b14 16->32
//#define SIZE_RAM_KEYBUF 128 // 1.2b9 32->128, 1.2b56 130にしたい
//#define SIZE_RAM_KEYBUF 66 // 1.2.3 128だった -> 1.2b57 64 (62文字) -> 1.3b2 66 (64文字)
#define SIZE_RAM_KEYBUF 128 // 1.2.3 128 -> 1.3b4 128に戻す (126文字)
#define SIZE_RAM_LINEBUF N_LINEBUF // 1.2
#define SIZE_RAM_I2CBUF 54 // 1.2b42, 1.3b2 1->32, 1.3b3 32->54 A-Zまでを保存できる52byte+2byte
// The physical backing store spans the whole virtual range #700-#7FFF.
// Alias windows (#800-#8CB and #C00-#DFF) have backing bytes in this span,
// but fresh_ram_ptr() redirects them to the array body at #5000.
#define SIZE_RAM 0x7900

#define OFFSET_RAM_PCG 0 // basic:#700
#define OFFSET_RAM_VAR (OFFSET_RAM_PCG + SIZE_RAM_PCG) // basic:#800
#define OFFSET_RAM_VRAM (OFFSET_RAM_VAR + SIZE_RAM_VAR) // basic:#900
#define OFFSET_RAM_VAR2 (OFFSET_RAM_VRAM + SIZE_RAM_VRAM) // basic:#C00
#define OFFSET_RAM_LIST (OFFSET_RAM_VAR2 + SIZE_RAM_VAR2) // basic:#E00
#define OFFSET_RAM_KEYBUF (OFFSET_RAM_LIST + SIZE_RAM_LIST) // basic:#4E02
#define OFFSET_RAM_LINEBUF (OFFSET_RAM_KEYBUF + SIZE_RAM_KEYBUF) // basic:#4E82
#define OFFSET_RAM_I2CBUF (OFFSET_RAM_LINEBUF + SIZE_RAM_LINEBUF) // basic:#4F4A
#define OFFSET_RAM_ARRAY 0x4900 // basic:#5000
#define OFFSET_RAM_WORK 0x7100 // basic:#7800

#define OFFSET_RAMROM ((0x100 - SIZE_PCG) * 8)

/*
SIZE_RAM = 4396 112C - (0x700) = 2604 #A2C -> 1.3b3 2636 #A4C
virtual address	description
#000-#6FF	character pattern (ROM)
#700-#7FF	PCG (RAM)
#800-#8CB	VAR alias (array bank 0 [0]-[101])
#8CC-#8FF	var A-Z
#900-#BFF	VRAM
#C00-#DFF	VAR2 alias (array bank 0 [102]-[357])
#E00-#4DFF	LIST (16KiB)
#4E00-#4E01	end of list (must be 0)
#4E02-#4E81	keybuf
#4E82-#4F49	linebuf (200byte)
#4F4A-#4F7F	i2cbuf (54byte)
#5000-#57FF	array bank 0 body [0]-[1023]
#5800-#77FF	array banks 1-16 bodies (256 elements each)
#7800-#7FFF	user work area (provisional)

x 110C-112B i2cbuf IoTコマンド (32byte) 1.3b2
*/

#ifdef USE_RAM_STRUCT

// z88dk-sccz80ではグローバル変数の宣言において以下の記法は
// error: Expecting constant expressionエラーとなってしまう
// 	char *p = (char *)(buf + 1);
// 	char *p = ((char *)buf + 1);
// しかし以下の記法は認められる（()の判定に問題があるようだ）
//	char *p = (char *)buf + 1; // OK
// 他に手段が無いため、RAM領域の構造体を用意することでこの問題を回避する

struct ram_struct {
	uint8 pcg[SIZE_RAM_PCG];
	int16 var[(SIZE_RAM_VAR + 1) / sizeof(int16)];
	uint8 vram[SIZE_RAM_VRAM];
	uint8 var2[SIZE_RAM_VAR2];
	char list[SIZE_RAM_LIST];
	char keybuf[SIZE_RAM_KEYBUF];
	char linebuf[SIZE_RAM_LINEBUF];
	int16 i2cbuf[(SIZE_RAM_I2CBUF + 1) / sizeof(int16)];
	uint8 reserved[OFFSET_RAM_ARRAY - (OFFSET_RAM_I2CBUF + SIZE_RAM_I2CBUF)];
	int16 array[SIZE_RAM_ARRAY / sizeof(int16)];
	uint8 work[SIZE_RAM_WORK];
} ram;

#define RAM_AREA ((uint8 *)&ram)
#define RAM_PCG ram.pcg
#define RAM_VAR ram.var
#define RAM_VRAM ram.vram
#define RAM_VAR2 ram.var2
#define RAM_LIST ram.list
#define RAM_KEYBUF ram.keybuf
#define RAM_LINEBUF ram.linebuf
#define RAM_I2CBUF ram.i2cbuf
#define RAM_ARRAY ram.array
#define RAM_WORK ram.work

#else
#if RAM_FIXED == 1

// RAMの先頭に持っていく、#700 == 0x10000000
//#define ram ((uint8_t*)0x10000000)

// RAMの仕様領域末尾に持っていく * ichigojam.mapファイル参照
//                0x00000000100000e0                _end_noinit = .
//#define ram ((uint8_t*)0x100000e0)
#define ram ((uint8_t*)0x10000000 + STACK_SIZE) // after stack

/*
memmap

4Kbyte ram
1152 byte for stack (other)
2688	RAM (1152+2688 = 3840)
224	for system
32	for ISP
*/

#else

uint8 ram[SIZE_RAM] __attribute__ ((aligned(4)));

#endif

#define RAM_AREA ram
#define RAM_PCG (RAM_AREA + OFFSET_RAM_PCG)
#define RAM_VAR (RAM_AREA + OFFSET_RAM_VAR)
#define RAM_VRAM (RAM_AREA + OFFSET_RAM_VRAM)
#define RAM_VAR2 (RAM_AREA + OFFSET_RAM_VAR2)
#define RAM_LIST (RAM_AREA + OFFSET_RAM_LIST)
#define RAM_KEYBUF (RAM_AREA + OFFSET_RAM_KEYBUF)
#define RAM_LINEBUF (RAM_AREA + OFFSET_RAM_LINEBUF)
#define RAM_I2CBUF (RAM_AREA + OFFSET_RAM_I2CBUF)
#define RAM_ARRAY (RAM_AREA + OFFSET_RAM_ARRAY)
#define RAM_WORK (RAM_AREA + OFFSET_RAM_WORK)

// セクション頭に持っていくと容量オーバーする
//uint8_t ram[SIZE_RAM] __attribute__((section(".ichigojam_ram")));
//uint8_t ram[SIZE_RAM] __attribute__((section(".bss")));
// token_expression5 が変わる

//extern uint8 _ichigojam_ram[SIZE_RAM]; // RAM先頭に設置する
//#define ram _ichigojam_ram

#endif

// Translate a FreshJam virtual address to a physical RAM byte.
// Returns NULL for ROM/out-of-range addresses.  The returned pointer is
// contiguous only within the current virtual segment; byte-wise users such
// as PEEK/POKE/COPY must translate every address so alias boundaries work.
static uint8* fresh_ram_ptr(int ad) {
    if (ad >= 0x800 && ad < 0x8cc) {
        return (uint8*)RAM_ARRAY + (ad - 0x800);
    }
    if (ad >= 0xc00 && ad < 0xe00) {
        return (uint8*)RAM_ARRAY + (102 * 2) + (ad - 0xc00);
    }
    if (ad >= OFFSET_RAMROM && ad < OFFSET_RAMROM + SIZE_RAM) {
        return RAM_AREA + (ad - OFFSET_RAMROM);
    }
    return 0;
}

#endif
