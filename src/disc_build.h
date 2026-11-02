#ifndef PSXF_GUARD_DISC_BUILD_H
#define PSXF_GUARD_DISC_BUILD_H

#if !defined(DISC1_ONLY) && !defined(DISC2_ONLY) && !defined(DISC3_ONLY) && !defined(DISC4_ONLY)
#error "Define one disc build macro: DISC1_ONLY, DISC2_ONLY, DISC3_ONLY, or DISC4_ONLY."
#elif (defined(DISC1_ONLY) + defined(DISC2_ONLY) + defined(DISC3_ONLY) + defined(DISC4_ONLY)) > 1
#error "Only one DISC*_ONLY macro can be defined at a time."
#endif

#if defined(DISC1_ONLY)
#define DISC_BUILD_ID 1
#elif defined(DISC2_ONLY)
#define DISC_BUILD_ID 2
#elif defined(DISC3_ONLY)
#define DISC_BUILD_ID 3
#elif defined(DISC4_ONLY)
#define DISC_BUILD_ID 4
#endif

// Cross-disc song handoff: MenuPage_Stage cannot play another disc's song
// in this executable (no defs or code for it), so it boots that disc's
// program with the pending pick stashed here. Our CRT0 hardcodes main's
// argv, so boot parameters cannot ride LoadExec: they live at this fixed
// high-RAM address instead. It sits below the BIOS/stack top, above every
// disc's heap end, and is only ever read once per boot (then cleared), so
// no heap allocation can reach it and a power-on boot just sees garbage
// (magic mismatch -> normal menu boot).
#define SWAPBOOT_ADDR 0x801FA000
#define SWAPBOOT_MAGIC 0x544F4F42u /* 'BOOT' */

typedef struct
{
	unsigned long magic;
	unsigned char disc;  /* required disc (1-4) */
	unsigned char id;    /* StageId (< StageId_Max, fits: 28 stages) */
	unsigned char diff;  /* StageDiff */
	unsigned char story; /* boolean */
	unsigned long sum;   /* magic ^ disc ^ id ^ diff ^ story ^ SWAPBOOT_XOR */
} SwapBootRequest;

#define SWAPBOOT_XOR 0x9E3779B9u

#endif
