/* gtavi-unlockfps.c -- runtime FPS unlocker, resolution scaler, performance
 * patcher & integrated VI-Patch modules for Grand Theft Auto VI
 * (PPSA01547 / PPSA29660 / PPSA38500) on a jailbroken PS5 / PS5 Pro.
 *
 * Base: ps5-fpsunlocker-gta6 v1.32
 * Integrated VI-Patch (1.9 / 1.9.1) features (enabled by default):
 *   1. Weather & Time in menu (vip_weather / vip_time_of_day rows + weather_fix)
 *   2. Post-processing in menu (No Vignette, No Dark Edges, No depth of field,
 *      No lens flare, No Motion Blur, No Bloom + Color filter rows/config)
 *   3. Camera & FOV in menu (First person toggle, First Person FOV row,
 *      fov.txt live FOV, Ultrawide aspect/FOV)
 *   4. Gyro aim (gyro state/constants + gyro.txt / gyrorows.txt)
 *   5. Freecam (R3 + D-pad Left, freecam.txt speed/look persistence)
 *   6. Character swap & outfits (Mandy / Vicky swapstream + No clothing)
 *   7. Hidden settings (VI-PATCH tab & strings table)
 *   8. Radio & audio control (Custom radio guards/triggers, vi-radio/radiocustom
 *      loader dispatch & volume/playback control)
 */
#include <arpa/inet.h>
#include <dirent.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#include "fg_runtime.h"

#ifndef HOST_TEST
#include <sys/syscall.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include "ptwalk.h"
#include "fg_runtime_blob.h"
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include <ps5/mdbg.h>
#endif

#define TOOL_VERSION "1.32-vip1.9.1"
#define PROC_NAME "gtavi_fps.elf"

static const char *const WANT_TITLE_IDS[] = {
    "PPSA01547", "PPSA29660", "PPSA38500"
};

#define DEFAULT_FPS         60u
#define MIN_FPS             30u
#define MAX_FPS             120u

#define DEFAULT_RES_PCT     50u
#define MIN_RES_PCT         25u
#define MAX_RES_PCT         100u

#define REFRESH_HZ_AUTO     0u
#define REFRESH_HZ_60       60u
#define REFRESH_HZ_120      120u
#define DEFAULT_REFRESH_HZ  REFRESH_HZ_AUTO

#define DEFAULT_OUTPUT_RES  0u
#define DEFAULT_PRO_RT_HALF 0u
#define DEFAULT_DAEMON      1u

#define DEFAULT_PRO_HIGHRES 0u
#define HEAP_PAGES_RVA      0x3e0fb71u
#define HEAP_SIZE_G_RVA     0xe3d1f20u
#define HEAP_PAGES_STOCK    0x3550u
#define HEAP_PAGES_ARRAY    0x4000u
#define NEW_ARRAY_RVA       0xdb10000u
#define NEW_ARRAY_END_RVA   0xdc86000u
#define HEAP_PAGES_MAX      ((NEW_ARRAY_END_RVA - NEW_ARRAY_RVA) / 8u)
#define LEA1_RVA            0x3e0fb7eu
#define LEA2_RVA            0x85310e3u
#define HEAP2_RVA           0x9d65778u
#define HEAP2_STOCK         0xc4700000ull
#define HEAP2_ADD           0x20000000ull
#define POOL_STOCK          0x185c00000ull
#define HEAP_MARGIN_MB      24.0
static const uint32_t POOL_RVAS[10] = {
    0xc7a3e1u, 0xc7a627u, 0x148f3b7u, 0x64a230eu, 0x67a2cf2u,
    0x8480de4u, 0x84811d7u, 0x85443a4u, 0x8b032ecu, 0x8b03968u
};

#define DEFAULT_BASE_HIGHRES  0u
#define BASE_HEAP_PAGES_RVA   0x3e0fb76u
#define BASE_HEAP_PAGES_STOCK 0x2d80u
#define BASE_HEAP_PAGES_MED   0x3800u
#define BASE_HEAP_PAGES_HI    0x4000u
#define BASE_HEAP2_RVA        0x9d65728u
#define BASE_HEAP2_STOCK      0xa9e00000ull
#define BASE_HEAP2_ADD_MED    0x10000000ull
#define BASE_HEAP2_ADD_HI     0x20000000ull

#define DEFAULT_CLOSE_FIX      1u
#define DEFAULT_WEATHER_FIX    1u
#define DEFAULT_MOTION_BLUR    0u

#define DEFAULT_PRO_TAA2U       0u
#define DEFAULT_LOW_SHADOWS     0u
#define DEFAULT_LOW_REFLECTIONS 0u
#define DEFAULT_LOW_VOLUMETRIC  0u
#define DEFAULT_LOD_SCALE       0u
#define MIN_LOD_SCALE           50u
#define MAX_LOD_SCALE           100u
#define DEFAULT_LOW_BVH         0u
#define DEFAULT_FG_PROBE        0u

/* Alle gekozen VI-Patch opties standaard ingeschakeld (1) */
#define DEFAULT_VIP_MENU_ROWS  1u
#define DEFAULT_VIP_POSTFX     1u
#define DEFAULT_VIP_CAMERA_FOV 1u
#define DEFAULT_VIP_GYRO       1u
#define DEFAULT_VIP_FREECAM    1u
#define DEFAULT_VIP_CHAR_SWAP  1u
#define DEFAULT_VIP_HIDDEN_SET 1u
#define DEFAULT_VIP_RADIO      1u

#define SITE1_RVA       0x3f73e51u
#define SITE1_LEN       6u
#define SITE2_RVA       0x40d2be1u
#define SITE2_LEN       7u
#define TIMESTEP_RVA    0x3f73ecdu
#define TIMESTEP_LEN    6u
#define TIMESTEP2_RVA   0x41ec831u
#define TIMESTEP2_LEN   8u

#define HZ1_A_RVA       0x44a326eu
#define HZ1_B_RVA       0x44a3288u
#define HZ2_A_RVA       0x851c81eu
#define HZ2_B_RVA       0x851c838u
#define HZ3_A_RVA       0x852228cu
#define HZ3_B_RVA       0x85222a7u

#define OUT_W_RVA       0x3f73db4u
#define OUT_H1_RVA      0x3f73dc9u
#define OUT_H2_RVA      0x3f73dd7u
#define OUT_LEN         6u

#define PRO_RT_HALF_RVA     0x6326444u
#define PRO_RT_HALF_LEN     3u
#define PRO_RT_HALF2_RVA    0x62fee1fu
#define PRO_RT_HALF2_LEN    4u
#define PRO_RT_HALF3_RVA    0x630e948u
#define PRO_RT_HALF3_LEN    6u
#define PRO_RT_HALF4_RVA    0x2998c33u
#define PRO_RT_HALF4_LEN    6u

#define CLOSE_FIX_RVA       0x65742c0u
#define CLOSE_FIX_LEN       7u
#define WEATHER_FIX_RVA     0x53bb0f0u
#define WEATHER_FIX_LEN     3u

#define PRO_TAA2U_RVA       0x2afc2c9u
#define PRO_TAA2U_LEN       3u

#define LOW_SHADOWS_RVA     0x3f74417u
#define LOW_SHADOWS_LEN     6u
#define LOW_SHADOWS2_RVA    0x3f74350u
#define LOW_SHADOWS2_LEN    6u
#define RT_DYN_SHADOWS_RVA  0x41bc678u
#define RT_LOD_SHADOWS_RVA  0x2f2e07du
#define RT_SHADOWS_LEN      6u

#define LOW_REFLECTIONS_RVA 0x3f73f11u
#define LOW_REFLECTIONS_LEN 7u

#define LOW_VOL1_RVA        0x3f741b9u
#define LOW_VOL2_RVA        0x3f741c5u
#define LOW_VOL_LEN         6u

#define LOD_SCALE_RVA       0x3f73f47u
#define LOD_SCALE_LEN       16u

#define LOW_BVH_RVA         0x3f7444fu
#define LOW_BVH_LEN         6u

#define MOTION_BLUR1_RVA    0x4067792u
#define MOTION_BLUR2_RVA    0x64bbf36u
#define MOTION_BLUR_LEN     6u

#define TAA2U_RVA 0x62eadc0u
#define TAA2U_LEN 18u

#define PSSR_RVA  0x62e6bc5u
#define PSSR_LEN  11u

#define G_TARGET_FRAMETIME_US_RVA 0xe3be220u
#define G_REQUESTED_FRAMELOCK_RVA 0xe7bbb08u
#define G_MIN_FRAME_SEC_RVA       0xabab49cu
#define G_TARGET_FRAME_SEC_RVA    0xabab4a0u
#define G_MOTION_BLUR_RVA         0xc62c3ecu

/* VI-Patch runtime RVAs (PPSA38500 01.002.001) */
#define VIP_DIR           "/data/vi-patch"
#define VIP_RADIO_DIR     VIP_DIR "/radio"
#define VIP_SETTINGS_PTR  0xE76F510u
#define VIP_WX_OBJ        0xD796A00u
#define VIP_RQ_WEATHER    0xE7C7F20u
#define VIP_RQ_TIME       0xE7C7F24u
#define VIP_RQ_SEASON     0xE7C7F28u
#define VIP_RQ_CYCLE      0xE7C7F2Cu
#define VIP_WFIX_KEY      0xE7C7F00u
#define VIP_MB_STR        0xC62C408u

#define VIP_FOV_S         0xE7C7F80u
#define VIP_FOV_SFP       0xE7C7F88u
#define VIP_UW_CAVE       0x8F6A220u
#define VIP_FOV_HOOK      0x8F6A2C1u
#define VIP_UW_SITE       0x196C03Cu

#define VIP_GY_S          0xE7C6B00u
#define VIP_GY_RO         0xE7C6C00u
#define VIP_FC_S          0xE7C7E00u

#define VIP_RC_CLONE      0xE7C6000u
#define VIP_RC_HASH       0xF60CF1EAu
#define VIP_RI_ST         0xE7C6E00u
#define VIP_RI_MAGIC      0x44415249u
#define VIP_PAD0_HELD     0xE063660u

#define CF_MODS_PTR 0xD797170u
#define CF_MODS_N   0xD797178u
#define CF_DICT_PTR 0xD797188u
#define CF_DICT_N   0xD797190u
#define CF_OV_IDX   0xD79C5A4u
#define CF_OV_STR   0xD79C5A8u
#define CF_OV_ON    0xD79C5ACu
#define CF_HOST_BUF 0xE7C7C00u
#define CF_HOST_MAX 21u
#define CF_HOST_GROUP 5000

#define FORCE120_CAVE_RVA   0x8f69500u
#define FORCE120_CAVE_START 0x8f68000u
#define FORCE120_CAVE_END   0x8f6a000u
#define FORCE120_SYM_RVA    0xa3eda00u
#define FORCE120_STATUS_RVA 0xdc86600u
#define FORCE120_GOT_RVA    0xa3eaa00u
#define FORCE120_GOT_START  0x9ecc000u
#define FORCE120_GOT_END    0xa3ed000u
#define FORCE120_SYM_TRIES  800u
#define FORCE120_SYM_USEC   5000u
#define FORCE120_GOT_GRACE  60u
#define FORCE120_WAIT_TRIES 300u
#define FORCE120_WAIT_USEC  50000u

struct force120_syms {
    uint64_t fn_open;
    uint64_t fn_is_supported;
    uint64_t fn_configure;
};
_Static_assert(sizeof(struct force120_syms) == 24, "force120_syms must be 24 bytes");

static const uint8_t FORCE120_CAVE[111] = {
    0x53, 0x41, 0x54, 0x48, 0x83, 0xec, 0x08,
    0x4c, 0x8d, 0x25, 0xf2, 0x44, 0x48, 0x01,
    0x41, 0xff, 0x14, 0x24,
    0x89, 0xc3,
    0x85, 0xdb,
    0x78, 0x4d,
    0x89, 0xdf,
    0xbe, 0x0f, 0x00, 0x00, 0x00,
    0x31, 0xd2, 0x31, 0xc9, 0x45, 0x31, 0xc0,
    0x41, 0xff, 0x54, 0x24, 0x08,
    0x85, 0xc0,
    0x7e, 0x23,
    0x89, 0xdf,
    0xbe, 0x0f, 0x00, 0x00, 0x00,
    0x31, 0xd2, 0x31, 0xc9, 0x45, 0x31, 0xc0,
    0x41, 0xff, 0x54, 0x24, 0x10,
    0x85, 0xc0,
    0x78, 0x0c,
    0xc7, 0x05, 0xb0, 0xd0, 0xd1, 0x04, 0x01, 0x00, 0x00, 0x00,
    0xeb, 0x13,
    0x83, 0x3d, 0xa7, 0xd0, 0xd1, 0x04, 0x00,
    0x75, 0x0a,
    0xc7, 0x05, 0x9b, 0xd0, 0xd1, 0x04, 0x02, 0x00, 0x00, 0x00,
    0x89, 0xd8,
    0x48, 0x83, 0xc4, 0x08,
    0x41, 0x5c, 0x5b, 0xc3
};

#define VO_REG_BUFS2_GOT_RVA     0xa3eaa28u
#define VO_SUBMIT_FLIP_GOT_RVA   0xa3eaa70u
#define VO_SET_FLIP_RATE_GOT_RVA 0xa3eaab8u
#define AGC_COMPUTE_GOT_RVA      0xa3eb488u
#define TAA2U_EXEC_VTABLE_RVA    0x0a34c548u
#define PSSR_EXEC_VTABLE_RVA     0x0a34c4a8u
#define TAA2U_EXEC_RVA           0x062eae60u
#define PSSR_EXEC_RVA            0x062e6c60u
#define FG_RT_REL_TRIES          200u
#define FG_RT_REL_USEC           50000u
#define FG_RT_WAIT_TRIES         3000u
#define FG_RT_WAIT_USEC          20000u

#define CTX_OFF 32u

static const uint8_t SITE1_CTX[64] = {
    0x00,0xc5,0xfa,0x10,0x0d,0x32,0x89,0xd0,0x05,0xba,0xe8,0x03,0x00,0x00,0xb9,0xe8,
    0x03,0x00,0x00,0x4c,0x8d,0x3d,0x65,0x78,0xdb,0xfd,0x89,0x05,0xe7,0x67,0xfa,0x07,
    0x8b,0x83,0x1c,0x0e,0x00,0x00,0xc6,0x05,0xaa,0x7c,0x84,0x0a,0xff,0x3d,0xe8,0x03,
    0x00,0x00,0x0f,0x42,0xd0,0x85,0xc0,0x0f,0x44,0xd1,0x48,0x8b,0x0d,0x9e,0xb6,0x7f
};
static const uint8_t SITE2_CTX[64] = {
    0x00,0x0f,0x82,0x96,0x00,0x00,0x00,0xc6,0x05,0x39,0x8f,0x6e,0x0a,0xff,0xc5,0xfa,
    0x10,0x0d,0x95,0x9b,0xba,0x05,0xba,0xe8,0x03,0x00,0x00,0xb9,0xe8,0x03,0x00,0x00,
    0x41,0x8b,0x86,0x04,0x02,0x00,0x00,0x3d,0xe8,0x03,0x00,0x00,0x0f,0x42,0xd0,0x85,
    0xc0,0x0f,0x44,0xd1,0xc5,0xea,0x2a,0xc2,0xc5,0xf2,0x5e,0xc0,0xc4,0xe1,0xfa,0x2c
};
static const uint8_t TIMESTEP_CTX[64] = {
    0x8b,0x05,0x5d,0xb6,0x7f,0x0a,0x48,0x8b,0x40,0x08,0x48,0x8b,0x08,0x48,0x8b,0x49,
    0x50,0x4c,0x39,0xf9,0x0f,0x85,0x70,0x08,0x00,0x00,0x48,0x05,0x08,0x08,0x00,0x00,
    0x8b,0x80,0x14,0x06,0x00,0x00,0xc4,0xe1,0xda,0x2a,0xc0,0xc5,0xfa,0x10,0x0d,0xfc,
    0x63,0xd0,0x05,0x31,0xc9,0xba,0x80,0x00,0x00,0x00,0xc5,0xf2,0x5e,0xc0,0xc5,0xfa
};
static const uint8_t TIMESTEP2_CTX[64] = {
    0x05,0xde,0xbe,0x56,0x0a,0x10,0x00,0x00,0x00,0x48,0x85,0xdb,0x48,0xb9,0xcd,0xcc,
    0x4c,0x3d,0x32,0x00,0x00,0x00,0xc7,0x05,0x6b,0xec,0x9b,0x06,0x3e,0xc3,0xae,0x39,
    0xc5,0xfa,0x11,0x05,0x67,0xec,0x9b,0x06,0xba,0x08,0x00,0x00,0x00,0x48,0x8b,0x3d,
    0xa3,0xbe,0x56,0x0a,0x0f,0x94,0x05,0x64,0xbe,0x56,0x0a,0x31,0xc0,0x48,0x8b,0x35
};
static const uint8_t TAA2U_CTX[64] = {
    0xf8,0x28,0x4d,0x90,0x4c,0x89,0xf7,0x8b,0x80,0x10,0xff,0xff,0xff,0xe9,0x57,0xff,
    0xff,0xff,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0xc4,0xe2,0x79,0x18,0x05,0x23,0x0c,0x99,0x03,0xc5,0xf8,0x13,0x87,0x90,0x00,0x00,
    0x00,0xc3,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc
};
static const uint8_t PSSR_CTX[64] = {
    0x08,0x48,0x8b,0x38,0x4c,0x8b,0x4f,0x50,0x48,0x8d,0x3d,0xfc,0x4a,0xa4,0xfb,0x49,
    0x39,0xf9,0x75,0x74,0x48,0x05,0x08,0x08,0x00,0x00,0x8b,0x80,0x60,0x04,0x00,0x00,
    0x41,0x81,0xf8,0x70,0x08,0x00,0x00,0x75,0x1a,0x81,0xf9,0x00,0x0f,0x00,0x00,0x75,
    0x12,0x83,0xf8,0x03,0x75,0x0d,0xc7,0x06,0xc0,0x08,0x00,0x00,0xb8,0xec,0x04,0x00
};
static const uint8_t HZ1_A_CTX[64] = {
    0xc0,0xc4,0xe1,0xfa,0x2c,0xf0,0x48,0xb8,0x3c,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
    0x48,0x89,0x05,0x27,0x88,0x31,0x0a,0x81,0xfb,0xff,0x00,0x00,0x00,0x75,0x1f,0xb8,
    0x3c,0x00,0x00,0x00,0x31,0xd2,0xbb,0x01,0x00,0x00,0x00,0xf7,0xf6,0xba,0x04,0x00,
    0x00,0x00,0x83,0xf8,0x04,0x0f,0x42,0xd0,0x83,0xfe,0x3d,0x0f,0x42,0xda,0x80,0x3d
};
static const uint8_t HZ1_B_CTX[64] = {
    0x00,0x00,0x00,0x75,0x1f,0xb8,0x3c,0x00,0x00,0x00,0x31,0xd2,0xbb,0x01,0x00,0x00,
    0x00,0xf7,0xf6,0xba,0x04,0x00,0x00,0x00,0x83,0xf8,0x04,0x0f,0x42,0xd0,0x83,0xfe,
    0x3d,0x0f,0x42,0xda,0x80,0x3d,0x95,0xaf,0xf1,0x09,0x02,0x88,0x1d,0x6f,0x88,0x31,
    0x0a,0x89,0x35,0x39,0xc0,0xf1,0x09,0x89,0x0d,0x07,0xbf,0xf1,0x09,0x0f,0x94,0x05
};
static const uint8_t HZ2_A_CTX[64] = {
    0x06,0xc4,0xe1,0xea,0x2a,0xc9,0xc5,0xfa,0x10,0x05,0x60,0xff,0x75,0x01,0xc5,0xfa,
    0x5e,0xc9,0xc4,0xe1,0xfa,0x2c,0xf1,0x81,0xfb,0xff,0x00,0x00,0x00,0x75,0x1f,0xb8,
    0x3c,0x00,0x00,0x00,0x31,0xd2,0xbb,0x01,0x00,0x00,0x00,0xf7,0xf6,0xba,0x04,0x00,
    0x00,0x00,0x83,0xf8,0x04,0x0f,0x42,0xd0,0x83,0xfe,0x3d,0x0f,0x42,0xda,0x80,0x3d
};
static const uint8_t HZ2_B_CTX[64] = {
    0x00,0x00,0x00,0x75,0x1f,0xb8,0x3c,0x00,0x00,0x00,0x31,0xd2,0xbb,0x01,0x00,0x00,
    0x00,0xf7,0xf6,0xba,0x04,0x00,0x00,0x00,0x83,0xf8,0x04,0x0f,0x42,0xd0,0x83,0xfe,
    0x3d,0x0f,0x42,0xda,0x80,0x3d,0xe5,0x19,0xea,0x05,0x02,0x88,0x1d,0xbf,0xf2,0x29,
    0x06,0x89,0x35,0x89,0x2a,0xea,0x05,0x89,0x0d,0x57,0x29,0xea,0x05,0x0f,0x94,0x05
};
static const uint8_t HZ3_A_CTX[64] = {
    0xc4,0xe1,0xfa,0x2c,0xf0,0x48,0xb8,0x3c,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x48,
    0x89,0x05,0x0a,0x98,0x29,0x06,0x41,0x81,0xfe,0xff,0x00,0x00,0x00,0x75,0x21,0xb8,
    0x3c,0x00,0x00,0x00,0x31,0xd2,0x41,0xbe,0x01,0x00,0x00,0x00,0xf7,0xf6,0xba,0x04,
    0x00,0x00,0x00,0x83,0xf8,0x04,0x0f,0x42,0xd0,0x83,0xfe,0x3d,0x44,0x0f,0x42,0xf2
};
static const uint8_t HZ3_B_CTX[64] = {
    0x00,0x00,0x75,0x21,0xb8,0x3c,0x00,0x00,0x00,0x31,0xd2,0x41,0xbe,0x01,0x00,0x00,
    0x00,0xf7,0xf6,0xba,0x04,0x00,0x00,0x00,0x83,0xf8,0x04,0x0f,0x42,0xd0,0x83,0xfe,
    0x3d,0x44,0x0f,0x42,0xf2,0x80,0x3d,0x75,0xbf,0xe9,0x05,0x02,0x44,0x88,0x35,0x4e,
    0x98,0x29,0x06,0x89,0x35,0x18,0xd0,0xe9,0x05,0x89,0x0d,0xe6,0xce,0xe9,0x05,0x0f
};
static const uint8_t OUT_W_CTX[64] = {
    0x31,0xc0,0x8b,0xbb,0x04,0x0e,0x00,0x00,0x48,0x8d,0x48,0x08,0x48,0x85,0xc0,0x48,
    0x0f,0x44,0xc8,0x3b,0xb9,0x4c,0x01,0x00,0x00,0x73,0x05,0xe8,0x8c,0xdc,0xac,0xff,
    0x8b,0x83,0x10,0x0e,0x00,0x00,0x4c,0x8d,0xa3,0x18,0x0c,0x00,0x00,0x39,0x05,0xbd,
    0x7c,0x84,0x0a,0x75,0x0e,0x8b,0x83,0x14,0x0e,0x00,0x00,0x89,0x05,0xb3,0x7c,0x84
};
static const uint8_t OUT_H1_CTX[64] = {
    0x4c,0x01,0x00,0x00,0x73,0x05,0xe8,0x8c,0xdc,0xac,0xff,0x8b,0x83,0x10,0x0e,0x00,
    0x00,0x4c,0x8d,0xa3,0x18,0x0c,0x00,0x00,0x39,0x05,0xbd,0x7c,0x84,0x0a,0x75,0x0e,
    0x8b,0x83,0x14,0x0e,0x00,0x00,0x89,0x05,0xb3,0x7c,0x84,0x0a,0xeb,0x1f,0x8b,0x8b,
    0x14,0x0e,0x00,0x00,0x39,0x0d,0xa5,0x7c,0x84,0x0a,0x89,0x05,0x9b,0x7c,0x84,0x0a
};
static const uint8_t OUT_H2_CTX[64] = {
    0x0e,0x00,0x00,0x4c,0x8d,0xa3,0x18,0x0c,0x00,0x00,0x39,0x05,0xbd,0x7c,0x84,0x0a,
    0x75,0x0e,0x8b,0x83,0x14,0x0e,0x00,0x00,0x89,0x05,0xb3,0x7c,0x84,0x0a,0xeb,0x1f,
    0x8b,0x8b,0x14,0x0e,0x00,0x00,0x39,0x0d,0xa5,0x7c,0x84,0x0a,0x89,0x05,0x9b,0x7c,
    0x84,0x0a,0x89,0x0d,0x99,0x7c,0x84,0x0a,0x74,0x05,0xe8,0x8a,0x1e,0x05,0x00,0xe8
};
static const uint8_t PRO_RT_HALF_CTX[64] = {
    0x1f,0x49,0x8b,0x06,0x48,0x3b,0x83,0x60,0x02,0x00,0x00,0x0f,0x85,0xb0,0x31,0x00,
    0x00,0x48,0x8d,0x65,0xd8,0x5b,0x41,0x5c,0x41,0x5d,0x41,0x5e,0x41,0x5f,0x5d,0xc3,
    0x8b,0x4f,0x54,0xb8,0x03,0x00,0x00,0x00,0x44,0x8b,0x97,0x40,0x01,0x00,0x00,0x44,
    0x8b,0x87,0xf8,0x01,0x00,0x00,0x44,0x8b,0x8f,0xfc,0x01,0x00,0x00,0x4c,0x8d,0x35
};
static const uint8_t CLOSE_FIX_CTX[64] = {
    0x88,0x01,0x00,0x00,0x4c,0x8b,0x25,0xfd,0x5c,0xe7,0x03,0x49,0x8b,0x04,0x24,0x48,
    0x89,0x45,0xd0,0x80,0x3d,0xfa,0x7d,0xae,0x05,0x00,0x0f,0x84,0x89,0x02,0x00,0x00,
    0x48,0x8d,0x9d,0x54,0xfe,0xff,0xff,0x48,0x89,0xdf,0xe8,0x71,0x27,0x9f,0x02,0x8b,
    0x03,0x4c,0x8d,0xbd,0x5c,0xfe,0xff,0xff,0x49,0xbd,0x53,0x41,0x56,0x45,0x44,0x41
};
static const uint8_t WEATHER_FIX_CTX[64] = {
    0x45,0x31,0xed,0xe9,0xbe,0xfd,0xff,0xff,0x45,0x31,0xff,0xe9,0x12,0xff,0xff,0xff,
    0xe8,0x1b,0xd9,0xba,0x03,0x0f,0x0b,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc,
    0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x8b,0x05,0xc8,0xbf,0x3d,0x08,
    0x48,0x89,0xd1,0x4c,0x8b,0x05,0xae,0xbf,0x3d,0x08,0x8b,0x15,0xbc,0xbf,0x3d,0x08
};
static const uint8_t PRO_TAA2U_CTX[64] = {
    0x48,0x89,0x45,0xe8,0xc7,0x03,0x00,0x00,0x00,0x00,0xe8,0x98,0xff,0xff,0xff,0x48,
    0x8b,0x05,0xb1,0x68,0x8d,0x08,0x48,0x8d,0x3d,0xaa,0x68,0x8d,0x08,0x48,0x89,0xde,
    0xff,0x50,0x10,0xe8,0x2f,0x00,0x00,0x00,0x48,0x8b,0x05,0xd8,0x6a,0x8d,0x08,0x48,
    0x8d,0x3d,0xd1,0x6a,0x8d,0x08,0x48,0x89,0xde,0xff,0x50,0x10,0x8b,0x03,0x49,0x8b
};
static const uint8_t LOW_SHADOWS_CTX[64] = {
    0x00,0x00,0xc5,0xfa,0x10,0x05,0xb3,0x8a,0xd0,0x05,0x88,0x05,0xd6,0x19,0xf1,0x07,
    0x8a,0x83,0x6d,0x0d,0x00,0x00,0xc5,0xf8,0x28,0xc8,0x88,0x05,0xd5,0x19,0xf1,0x07,
    0x8b,0x83,0x64,0x0c,0x00,0x00,0x48,0x83,0xf8,0x03,0x77,0x0c,0x48,0x8d,0x0d,0x76,
    0xb8,0xb3,0x05,0xc5,0xfa,0x10,0x0c,0x81,0xc5,0xfa,0x5e,0xc1,0xc4,0xe2,0x79,0x18
};
static const uint8_t LOW_REFLECTIONS_CTX[64] = {
    0xff,0xff,0xc5,0xfa,0x11,0x05,0xa5,0x75,0xc3,0x06,0x0f,0xb6,0x83,0x18,0x0e,0x00,
    0x00,0x83,0xc8,0x02,0x89,0x05,0xb9,0x7b,0x84,0x0a,0x8b,0x05,0xbf,0xe3,0xf5,0x07,
    0x83,0xbb,0x88,0x0c,0x00,0x00,0x00,0xc6,0x05,0xcd,0x17,0xf6,0x07,0x01,0x0f,0x9f,
    0xc1,0xc4,0xe2,0x71,0xf7,0xd2,0x8d,0x71,0x07,0x89,0x0d,0xa0,0xe3,0xf5,0x07,0x89
};
static const uint8_t PRO_RT_HALF2_CTX[64] = {
    0x00,0xff,0xce,0x83,0xfe,0x0e,0x77,0x16,0x89,0xf0,0x48,0x8d,0x0d,0x08,0x3a,0xba,
    0x03,0x48,0x8d,0x15,0x3d,0x3a,0xba,0x03,0x8b,0x0c,0x81,0x8b,0x3c,0x82,0x89,0xc8,
    0x45,0x8b,0x7e,0x54,0x41,0x0f,0xaf,0xc9,0x41,0x0f,0xaf,0xc0,0x99,0xf7,0xff,0x41,
    0x89,0xc4,0x89,0x45,0xa0,0x89,0xc8,0x99,0xf7,0xff,0x48,0x83,0x3d,0x37,0x81,0x3b
};
static const uint8_t PRO_RT_HALF3_CTX[64] = {
    0x0b,0x46,0x08,0x48,0x8d,0x15,0x7e,0xcd,0xa1,0xfb,0x48,0x8b,0x40,0x08,0x48,0x8b,
    0x08,0x48,0x8b,0x49,0x50,0x48,0x39,0xd1,0x75,0x1a,0x48,0x05,0x08,0x08,0x00,0x00,
    0x8b,0xb8,0x64,0x04,0x00,0x00,0xe8,0xad,0xa5,0xf3,0xfd,0xc6,0x05,0x3e,0xfb,0x5f,
    0x04,0x01,0x5d,0xc3,0x48,0x89,0xc7,0xff,0xd1,0xeb,0xe5,0xcc,0xcc,0xcc,0xcc,0xcc
};
static const uint8_t PRO_RT_HALF4_CTX[64] = {
    0x68,0xdd,0x0b,0x48,0x8d,0x15,0x93,0x2a,0x39,0xff,0x48,0x8b,0x40,0x08,0x48,0x8b,
    0x08,0x48,0x8b,0x49,0x50,0x48,0x39,0xd1,0x75,0x4c,0x48,0x05,0x08,0x08,0x00,0x00,
    0x8b,0xb8,0x64,0x04,0x00,0x00,0xe8,0xc2,0x02,0x8b,0x01,0xb0,0x01,0x88,0x05,0x52,
    0x58,0xf7,0x07,0x88,0x05,0xf8,0x7a,0xa5,0x08,0x49,0x8b,0x07,0x48,0x3b,0x43,0x48
};
static const uint8_t LOW_VOL1_CTX[64] = {
    0x79,0x0c,0x83,0x10,0x0d,0x00,0x00,0x03,0xc5,0xf8,0x11,0x05,0x77,0x8c,0x41,0x08,
    0xc5,0xfa,0x10,0x83,0x1c,0x0d,0x00,0x00,0xc5,0xfa,0x11,0x05,0x77,0x8c,0x41,0x08,
    0x8b,0x83,0xa8,0x0d,0x00,0x00,0x89,0x05,0xa3,0x0b,0xed,0x07,0x8b,0x83,0xa4,0x0d,
    0x00,0x00,0x89,0x05,0x9b,0x0b,0xed,0x07,0x8b,0x83,0x58,0x0c,0x00,0x00,0x89,0x05
};
static const uint8_t LOW_VOL2_CTX[64] = {
    0x77,0x8c,0x41,0x08,0xc5,0xfa,0x10,0x83,0x1c,0x0d,0x00,0x00,0xc5,0xfa,0x11,0x05,
    0x77,0x8c,0x41,0x08,0x8b,0x83,0xa8,0x0d,0x00,0x00,0x89,0x05,0xa3,0x0b,0xed,0x07,
    0x8b,0x83,0xa4,0x0d,0x00,0x00,0x89,0x05,0x9b,0x0b,0xed,0x07,0x8b,0x83,0x58,0x0c,
    0x00,0x00,0x89,0x05,0xaf,0x12,0x14,0x09,0x8a,0x83,0x90,0x0d,0x00,0x00,0x88,0x05
};
static const uint8_t LOW_SHADOWS2_CTX[64] = {
    0x8b,0x05,0xda,0xb1,0x7f,0x0a,0x48,0x8b,0x40,0x08,0x48,0x8b,0x08,0x48,0x8b,0x49,
    0x50,0x4c,0x39,0xf9,0x0f,0x85,0xce,0x03,0x00,0x00,0x48,0x05,0x08,0x08,0x00,0x00,
    0x8b,0x80,0x68,0x05,0x00,0x00,0x85,0xc0,0x7e,0x18,0x31,0xc9,0x83,0xf8,0x02,0x0f,
    0x95,0xc1,0x83,0xc1,0x0b,0x83,0xf8,0x01,0xb8,0x07,0x00,0x00,0x00,0x0f,0x45,0xc1
};
static const uint8_t RT_DYN_SHADOWS_CTX[64] = {
    0xc5,0x75,0x06,0x48,0x8d,0x15,0x4e,0xf0,0xb6,0xfd,0x48,0x8b,0x40,0x08,0x48,0x8b,
    0x08,0x48,0x8b,0x49,0x50,0x48,0x39,0xd1,0x75,0x6b,0x48,0x05,0x08,0x08,0x00,0x00,
    0x8a,0x88,0x4d,0x05,0x00,0x00,0x88,0x0d,0x7c,0xb1,0xcb,0x07,0x31,0xc9,0x83,0xb8,
    0x48,0x05,0x00,0x00,0x00,0x88,0x0d,0x86,0xaa,0xfa,0x07,0x88,0x0d,0x81,0xaa,0xfa
};
static const uint8_t RT_LOD_SHADOWS_CTX[64] = {
    0x41,0x89,0xc7,0x41,0xd1,0xfd,0x41,0xd1,0xff,0x83,0xbb,0x34,0x01,0x00,0x00,0x00,
    0x45,0x89,0xea,0x44,0x89,0xbd,0x2c,0xff,0xff,0xff,0x41,0x0f,0x95,0x44,0x24,0x0d,
    0x8a,0x8b,0x3c,0x01,0x00,0x00,0x41,0x88,0x4c,0x24,0x0c,0x0f,0x84,0x0a,0x01,0x00,
    0x00,0x8b,0xb3,0x40,0x01,0x00,0x00,0x44,0x8b,0x83,0xf8,0x01,0x00,0x00,0x44,0x8b
};
static const uint8_t LOD_SCALE_CTX[64] = {
    0x8d,0x71,0x07,0x89,0x0d,0xa0,0xe3,0xf5,0x07,0x89,0x15,0x82,0xe3,0xf5,0x07,0x89,
    0x35,0x80,0xe3,0xf5,0x07,0x39,0xc8,0x74,0x07,0xc6,0x05,0x79,0x09,0xf1,0x07,0x01,
    0xc5,0xfa,0x10,0x83,0xe8,0x0c,0x00,0x00,0xc5,0xfa,0x11,0x05,0xb1,0x29,0x82,0x09,
    0xe8,0xd4,0xf3,0x43,0x02,0x8b,0xbb,0x84,0x0c,0x00,0x00,0x8b,0xb3,0x3c,0x0d,0x00
};
static const uint8_t LOW_BVH_CTX[64] = {
    0xc5,0xfa,0x5e,0xc1,0xc4,0xe2,0x79,0x18,0xc8,0xc5,0xf8,0x11,0x0d,0x40,0x27,0xf1,
    0x07,0xc5,0xfa,0x11,0x05,0x48,0x27,0xf1,0x07,0xc6,0x05,0x00,0x29,0xf1,0x07,0x01,
    0x8b,0x83,0xbc,0x0c,0x00,0x00,0x89,0x05,0xb9,0x54,0x9a,0x06,0x8b,0x83,0x80,0x0d,
    0x00,0x00,0x89,0x05,0xc5,0x02,0xf1,0x07,0x8b,0x93,0x74,0x0c,0x00,0x00,0x8b,0x83
};
static const uint8_t MOTION_BLUR1_CTX[64] = {
    0xc5,0xfa,0x11,0x0d,0x76,0x4c,0x5c,0x08,0xc5,0xfa,0x11,0x0d,0xba,0x4c,0x5c,0x08,
    0xc5,0xfa,0x10,0x80,0x30,0x05,0x00,0x00,0xc5,0xfa,0x11,0x05,0x62,0x4c,0x5c,0x08,
    0x8a,0x80,0x28,0x05,0x00,0x00,0x88,0x05,0x4e,0x4c,0x5c,0x08,0x5d,0xe9,0x9c,0x59,
    0x93,0xfe,0x48,0x89,0xc7,0xff,0xd1,0xc5,0xfa,0x10,0x05,0x3f,0x4c,0x5c,0x08,0xeb
};
static const uint8_t MOTION_BLUR2_CTX[64] = {
    0x00,0xc5,0xfa,0x10,0x80,0x30,0x05,0x00,0x00,0x48,0x63,0x0d,0x8e,0xcd,0x8f,0x04,
    0xc5,0xf0,0x57,0xc9,0xc5,0xe8,0x57,0xd2,0xc5,0xfa,0x11,0x05,0xbe,0x04,0x17,0x06,
    0x8a,0x80,0x28,0x05,0x00,0x00,0x88,0x05,0xaa,0x04,0x17,0x06,0x48,0x85,0xc9,0x0f,
    0x8e,0x1a,0x02,0x00,0x00,0x48,0x8d,0x15,0x5e,0xcd,0x8f,0x04,0x45,0x31,0xff,0x48
};

#ifndef LOG_DIR
#define LOG_DIR "/data/gtavi-unlockfps"
#endif
#define LOG_PATH  LOG_DIR "/gtavi-unlockfps.log"
#define CONF_PATH LOG_DIR "/fps.txt"
#define LOCK_PORT 47961

#define POLL_USEC       100000u
#define EARLY_POLL_USEC 50000u
#define FAST_POLL_USEC  1000u
#define IDLE_POLL_USEC  500000u
#define WAIT_TIMEOUT_MS 600000ul
#define LIST_TRIES      5u
#define RESOLVE_TRIES   60u
#define RESOLVE_USEC    100000u
#define WRITE_TRIES     3u
#define WRITE_USEC      100000u

enum {
    EXIT_OK = 0,
    EXIT_ALREADY_RUNNING = 1,
    EXIT_NO_GAME = 3,
    EXIT_NO_TARGET = 5,
    EXIT_WRITE_FAIL = 7,
    EXIT_NO_PROC_LIST = 8,
};

typedef struct notify_request {
    char useless1[45];
    char message[3075];
} notify_request_t;

#ifndef HOST_TEST
int sceKernelSendNotificationRequest(int, notify_request_t *, size_t, int);
int sceKernelGetAppInfo(pid_t pid, void *info);
#endif

static FILE *g_log;
static struct timespec g_t0;
static uint32_t g_target_fps = DEFAULT_FPS;
static uint32_t g_res_pct = DEFAULT_RES_PCT;
static uint32_t g_refresh_hz = DEFAULT_REFRESH_HZ;
static uint32_t g_output_res = DEFAULT_OUTPUT_RES;
static uint32_t g_pro_rt_half = DEFAULT_PRO_RT_HALF;
static uint32_t g_daemon = DEFAULT_DAEMON;
static uint32_t g_pro_highres = DEFAULT_PRO_HIGHRES;
static uint32_t g_close_fix = DEFAULT_CLOSE_FIX;
static uint32_t g_weather_fix = DEFAULT_WEATHER_FIX;
static uint32_t g_motion_blur = DEFAULT_MOTION_BLUR;
static uint32_t g_pro_taa2u = DEFAULT_PRO_TAA2U;
static uint32_t g_low_shadows = DEFAULT_LOW_SHADOWS;
static uint32_t g_low_reflections = DEFAULT_LOW_REFLECTIONS;
static uint32_t g_low_volumetric = DEFAULT_LOW_VOLUMETRIC;
static uint32_t g_lod_scale = DEFAULT_LOD_SCALE;
static uint32_t g_low_bvh = DEFAULT_LOW_BVH;
static uint32_t g_base_highres = DEFAULT_BASE_HIGHRES;
static uint32_t g_fg_probe = DEFAULT_FG_PROBE;

static uint32_t g_vip_menu_rows = DEFAULT_VIP_MENU_ROWS;
static uint32_t g_vip_postfx = DEFAULT_VIP_POSTFX;
static uint32_t g_vip_camera_fov = DEFAULT_VIP_CAMERA_FOV;
static uint32_t g_vip_gyro = DEFAULT_VIP_GYRO;
static uint32_t g_vip_freecam = DEFAULT_VIP_FREECAM;
static uint32_t g_vip_char_swap = DEFAULT_VIP_CHAR_SWAP;
static uint32_t g_vip_hidden_set = DEFAULT_VIP_HIDDEN_SET;
static uint32_t g_vip_radio = DEFAULT_VIP_RADIO;

static float g_scale;
static uint32_t g_res_w, g_res_h;
static uint32_t g_heap_pages;

static unsigned long elapsed_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (unsigned long)((long long)(t.tv_sec - g_t0.tv_sec) * 1000 +
                           (t.tv_nsec - g_t0.tv_nsec) / 1000000);
}

static int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void log_open(void) {
    mkdir(LOG_DIR, 0777);
    mkdir(VIP_DIR, 0777);
    mkdir(VIP_RADIO_DIR, 0777);
    g_log = fopen(LOG_PATH, "w");
}

static void logmsg(const char *lvl, const char *fmt, ...) {
    char msg[256];
    unsigned long ms = elapsed_ms();
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    if (g_log) {
        fprintf(g_log, "[%4lu.%03lu] %-4s %s\n", ms / 1000, ms % 1000, lvl, msg);
        fflush(g_log);
        fsync(fileno(g_log));
    }
#ifndef HOST_TEST
    klog_printf("[gtavi-unlockfps] %s %s\n", lvl, msg);
#else
    fprintf(stderr, "[gtavi-unlockfps] %s %s\n", lvl, msg);
#endif
}

static void send_notification(const char *prefix, const char *fmt, va_list ap) {
    notify_request_t req;
    memset(&req, 0, sizeof(req));
    strcpy(req.message, prefix);
    vsnprintf(req.message + strlen(req.message),
              sizeof(req.message) - strlen(req.message), fmt, ap);
    logmsg("NOTE", "%s", req.message);
#ifndef HOST_TEST
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
#endif
}

static void notify(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    send_notification("GTAVI Unlock FPS: ", fmt, ap);
    va_end(ap);
}

#define PID_PATH "/data/gtavi-unlockfps.pid"
static int g_lock = -1;

static void write_pid_file(void) {
#ifndef HOST_TEST
    FILE *f = fopen(PID_PATH, "w");
    if (f) {
        fprintf(f, "%ld\n", (long)getpid());
        fclose(f);
    }
#endif
}

static void stop_old_instance(int sig) {
#ifndef HOST_TEST
    pid_t me = getpid();
    FILE *f = fopen(PID_PATH, "r");
    if (f) {
        long p = 0;
        if (fscanf(f, "%ld", &p) == 1 && p > 0 && (pid_t)p != me)
            kill((pid_t)p, sig);
        fclose(f);
    }
    {
        int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
        size_t size = 0;
        uint8_t *buf, *ptr;
        if (!sysctl(mib, 4, NULL, &size, NULL, 0) && size > 0 && (buf = malloc(size))) {
            if (!sysctl(mib, 4, buf, &size, NULL, 0)) {
                for (ptr = buf; ptr < buf + size;) {
                    struct kinfo_proc *ki = (struct kinfo_proc *)ptr;
                    if (ki->ki_structsize <= 0)
                        break;
                    ptr += ki->ki_structsize;
                    if (ki->ki_pid > 0 && ki->ki_pid != me &&
                        (!strcmp(ki->ki_tdname, PROC_NAME) || !strcmp(ki->ki_comm, PROC_NAME)))
                        kill(ki->ki_pid, sig);
                }
            }
            free(buf);
        }
    }
#else
    (void)sig;
#endif
}

static int lock_instance(int *replaced) {
    struct sockaddr_in sa;
    int attempt;
    *replaced = 0;
    g_lock = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_lock < 0)
        return 0;
    memset(&sa, 0, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_port = htons(LOCK_PORT);
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (!bind(g_lock, (struct sockaddr *)&sa, sizeof(sa))) {
        write_pid_file();
        return 0;
    }
    stop_old_instance(SIGTERM);
    for (attempt = 0; attempt < 26; attempt++) {
        if (attempt == 20)
            stop_old_instance(SIGKILL);
        usleep(50000);
        if (!bind(g_lock, (struct sockaddr *)&sa, sizeof(sa))) {
            *replaced = 1;
            write_pid_file();
            return 0;
        }
    }
    close(g_lock);
    g_lock = -1;
    return -1;
}

static const char *refresh_hz_str(uint32_t hz) {
    if (hz == REFRESH_HZ_AUTO) return "auto";
    if (hz == REFRESH_HZ_120)  return "120";
    return "60";
}

static int parse_refresh_hz(const char *s, uint32_t *out) {
    int v;
    while (*s == ' ' || *s == '\t')
        s++;
    if ((s[0] == 'a' || s[0] == 'A') && (s[1] == 'u' || s[1] == 'U') &&
        (s[2] == 't' || s[2] == 'T') && (s[3] == 'o' || s[3] == 'O') &&
        (s[4] == '\0' || s[4] == '\n' || s[4] == '\r' ||
         s[4] == ' ' || s[4] == '\t' || s[4] == '#')) {
        *out = REFRESH_HZ_AUTO;
        return 0;
    }
    v = atoi(s);
    if (v == 60)  { *out = REFRESH_HZ_60;  return 0; }
    if (v == 120) { *out = REFRESH_HZ_120; return 0; }
    return -1;
}

static void parse_bool_opt(const char *line, const char *key, size_t klen, uint32_t *dst) {
    char *eq = strchr(line, '=');
    int v;
    if (!eq || strncmp(line, key, klen))
        return;
    v = atoi(eq + 1);
    if (v == 0 || v == 1)
        *dst = (uint32_t)v;
    else
        logmsg("WARN", "ignoring %s=%d (must be 0 or 1)", key, v);
}

static void load_settings(void) {
    char line[128];
    FILE *f;

    g_pro_highres = DEFAULT_PRO_HIGHRES;
    g_target_fps = DEFAULT_FPS;
    g_res_pct = DEFAULT_RES_PCT;
    g_refresh_hz = DEFAULT_REFRESH_HZ;
    g_output_res = DEFAULT_OUTPUT_RES;
    g_pro_rt_half = DEFAULT_PRO_RT_HALF;
    g_daemon = DEFAULT_DAEMON;
    g_close_fix = DEFAULT_CLOSE_FIX;
    g_weather_fix = DEFAULT_WEATHER_FIX;
    g_motion_blur = DEFAULT_MOTION_BLUR;
    g_pro_taa2u = DEFAULT_PRO_TAA2U;
    g_low_shadows = DEFAULT_LOW_SHADOWS;
    g_low_reflections = DEFAULT_LOW_REFLECTIONS;
    g_low_volumetric = DEFAULT_LOW_VOLUMETRIC;
    g_lod_scale = DEFAULT_LOD_SCALE;
    g_low_bvh = DEFAULT_LOW_BVH;
    g_base_highres = DEFAULT_BASE_HIGHRES;
    g_fg_probe = DEFAULT_FG_PROBE;

    g_vip_menu_rows = DEFAULT_VIP_MENU_ROWS;
    g_vip_postfx = DEFAULT_VIP_POSTFX;
    g_vip_camera_fov = DEFAULT_VIP_CAMERA_FOV;
    g_vip_gyro = DEFAULT_VIP_GYRO;
    g_vip_freecam = DEFAULT_VIP_FREECAM;
    g_vip_char_swap = DEFAULT_VIP_CHAR_SWAP;
    g_vip_hidden_set = DEFAULT_VIP_HIDDEN_SET;
    g_vip_radio = DEFAULT_VIP_RADIO;

    f = fopen(CONF_PATH, "r");
    if (!f) {
        f = fopen(CONF_PATH, "w");
        if (f) {
            fprintf(f, "fps=%u\n"
                       "res_pct=%u\n"
                       "refresh_hz=%s\n"
                       "output_res=%u\n"
                       "motion_blur=%u\n"
                       "pro_highres=%u\n"
                       "pro_rt_half=%u\n"
                       "pro_taa2u=%u\n"
                       "low_shadows=%u\n"
                       "low_reflections=%u\n"
                       "low_volumetric=%u\n"
                       "lod_scale=%u\n"
                       "low_bvh=%u\n"
                       "base_highres=%u\n"
                       "close_fix=%u\n"
                       "weather_fix=%u\n"
                       "daemon=%u\n"
                       "fg=%u\n"
                       "vip_menu_rows=%u\n"
                       "vip_postfx=%u\n"
                       "vip_camera_fov=%u\n"
                       "vip_gyro=%u\n"
                       "vip_freecam=%u\n"
                       "vip_char_swap=%u\n"
                       "vip_hidden_set=%u\n"
                       "vip_radio=%u\n",
                       DEFAULT_FPS, DEFAULT_RES_PCT, refresh_hz_str(DEFAULT_REFRESH_HZ),
                       DEFAULT_OUTPUT_RES, DEFAULT_MOTION_BLUR, DEFAULT_PRO_HIGHRES,
                       DEFAULT_PRO_RT_HALF, DEFAULT_PRO_TAA2U, DEFAULT_LOW_SHADOWS,
                       DEFAULT_LOW_REFLECTIONS, DEFAULT_LOW_VOLUMETRIC, DEFAULT_LOD_SCALE,
                       DEFAULT_LOW_BVH, DEFAULT_BASE_HIGHRES, DEFAULT_CLOSE_FIX,
                       DEFAULT_WEATHER_FIX, DEFAULT_DAEMON, DEFAULT_FG_PROBE,
                       DEFAULT_VIP_MENU_ROWS, DEFAULT_VIP_POSTFX, DEFAULT_VIP_CAMERA_FOV,
                       DEFAULT_VIP_GYRO, DEFAULT_VIP_FREECAM, DEFAULT_VIP_CHAR_SWAP,
                       DEFAULT_VIP_HIDDEN_SET, DEFAULT_VIP_RADIO);
            fclose(f);
            logmsg("INFO", "wrote default settings to %s", CONF_PATH);
        }
        return;
    }

    while (fgets(line, sizeof(line), f)) {
        char *eq = strchr(line, '=');
        int v;
        if (line[0] == '#' || !eq)
            continue;
        v = atoi(eq + 1);
        if (!strncmp(line, "fps", 3)) {
            if (v >= (int)MIN_FPS && v <= (int)MAX_FPS)
                g_target_fps = (uint32_t)v;
        } else if (!strncmp(line, "res_pct", 7)) {
            if (v == 0 || (v >= (int)MIN_RES_PCT && v <= (int)MAX_RES_PCT))
                g_res_pct = (uint32_t)v;
        } else if (!strncmp(line, "refresh_hz", 10)) {
            uint32_t hz = 0;
            if (!parse_refresh_hz(eq + 1, &hz))
                g_refresh_hz = hz;
        } else if (!strncmp(line, "output_res", 10)) {
            if (v == 0 || v == 1080 || v == 1440)
                g_output_res = (uint32_t)v;
        } else if (!strncmp(line, "low_shadows", 11)) {
            if (v >= 0 && v <= 3)
                g_low_shadows = (uint32_t)v;
        } else if (!strncmp(line, "lod_scale", 9)) {
            if (v == 0 || (v >= (int)MIN_LOD_SCALE && v <= (int)MAX_LOD_SCALE))
                g_lod_scale = (uint32_t)v;
        } else if ((!strncmp(line, "fg", 2) && (line[2] == '=' || line[2] == ' ' || line[2] == '\t')) ||
                   (!strncmp(line, "fg_probe", 8) && (line[8] == '=' || line[8] == ' ' || line[8] == '\t'))) {
            if (v == 0 || v == 1)
                g_fg_probe = (uint32_t)v;
        } else {
            parse_bool_opt(line, "pro_rt_half", 11, &g_pro_rt_half);
            parse_bool_opt(line, "pro_highres", 11, &g_pro_highres);
            parse_bool_opt(line, "close_fix", 9, &g_close_fix);
            parse_bool_opt(line, "weather_fix", 11, &g_weather_fix);
            parse_bool_opt(line, "motion_blur", 11, &g_motion_blur);
            parse_bool_opt(line, "pro_taa2u", 9, &g_pro_taa2u);
            parse_bool_opt(line, "low_reflections", 15, &g_low_reflections);
            parse_bool_opt(line, "low_volumetric", 14, &g_low_volumetric);
            parse_bool_opt(line, "low_bvh", 7, &g_low_bvh);
            parse_bool_opt(line, "base_highres", 12, &g_base_highres);
            parse_bool_opt(line, "daemon", 6, &g_daemon);
            parse_bool_opt(line, "vip_menu_rows", 13, &g_vip_menu_rows);
            parse_bool_opt(line, "vip_postfx", 10, &g_vip_postfx);
            parse_bool_opt(line, "vip_camera_fov", 14, &g_vip_camera_fov);
            parse_bool_opt(line, "vip_gyro", 8, &g_vip_gyro);
            parse_bool_opt(line, "vip_freecam", 11, &g_vip_freecam);
            parse_bool_opt(line, "vip_char_swap", 13, &g_vip_char_swap);
            parse_bool_opt(line, "vip_hidden_set", 14, &g_vip_hidden_set);
            parse_bool_opt(line, "vip_radio", 9, &g_vip_radio);
        }
    }
    fclose(f);
}

#define APP_INFO_LEN 0x100
#define MAX_EBOOTS   16

struct eboot_proc {
    uint32_t pid;
    char titleid[16];
};

static int proc_read(uint32_t pid, uint64_t addr, uint8_t *out, uint32_t len) {
#ifndef HOST_TEST
    return mdbg_copyout((pid_t)pid, (intptr_t)addr, out, len) ? -1 : 0;
#else
    (void)pid; (void)addr; (void)out; (void)len;
    return -1;
#endif
}

static int proc_write(uint32_t pid, uint64_t addr, const uint8_t *data,
                      uint32_t len) {
#ifndef HOST_TEST
    if ((kernel_get_fw_version() & 0xffff0000u) >= 0x08400000u) {
        int rc = ptwalk_write(pid, addr, data, len);
        if (rc == PTWALK_OK)
            return 0;
        logmsg("WARN", "DMAP write failed (rc %d), trying mdbg", rc);
    }
    return mdbg_copyin((pid_t)pid, data, (intptr_t)addr, len) ? -1 : 0;
#else
    (void)pid; (void)addr; (void)data; (void)len;
    return -1;
#endif
}

static int eboot_base(uint32_t pid, uint64_t *base) {
#ifndef HOST_TEST
    uint32_t handle;
    intptr_t b;
    if (kernel_dynlib_handle((pid_t)pid, "eboot.bin", &handle))
        return -1;
    b = kernel_dynlib_mapbase_addr((pid_t)pid, handle);
    if (b <= 0)
        return -1;
    *base = (uint64_t)b;
    return 0;
#else
    (void)pid; (void)base;
    return -1;
#endif
}

#ifndef HOST_TEST
static int find_titleid(const uint8_t *info, size_t len, char out[16]) {
    size_t i, k;
    for (i = 0; i + 9 <= len; i++) {
        for (k = 0; k < 9; k++) {
            uint8_t c = info[i + k];
            if (k < 4 ? (c < 'A' || c > 'Z') : (c < '0' || c > '9'))
                break;
        }
        if (k == 9 && (i + 9 == len || info[i + 9] < '0' || info[i + 9] > '9')) {
            memcpy(out, info + i, 9);
            out[9] = 0;
            return 0;
        }
    }
    strcpy(out, "?");
    return -1;
}
#endif

static int list_eboot_procs(struct eboot_proc out[MAX_EBOOTS], unsigned *count) {
#ifndef HOST_TEST
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t size = 0;
    uint8_t *buf, *p;
    uint8_t info[APP_INFO_LEN];
    *count = 0;
    if (sysctl(mib, 4, NULL, &size, NULL, 0) || !(buf = malloc(size)))
        return -1;
    if (sysctl(mib, 4, buf, &size, NULL, 0)) {
        free(buf);
        return -1;
    }
    for (p = buf; p < buf + size && *count < MAX_EBOOTS;) {
        struct kinfo_proc *ki = (struct kinfo_proc *)p;
        if (ki->ki_structsize <= 0)
            break;
        p += ki->ki_structsize;
        if (strncmp(ki->ki_comm, "eboot.bin", 9) || ki->ki_pid <= 0)
            continue;
        memset(info, 0, sizeof(info));
        if (sceKernelGetAppInfo(ki->ki_pid, info))
            continue;
        out[*count].pid = (uint32_t)ki->ki_pid;
        find_titleid(info, sizeof(info), out[*count].titleid);
        (*count)++;
    }
    free(buf);
    return 0;
#else
    (void)out;
    *count = 0;
    return 0;
#endif
}

struct patch_site {
    const char *name;
    uint32_t rva;
    uint32_t len;
    const uint8_t *ctx;
    uint8_t patch[24];
};

static void put32le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t float_bits(float f) {
    uint32_t u;
    memcpy(&u, &f, sizeof(u));
    return u;
}

static int ctx_matches_site(const uint8_t cur[64], const struct patch_site *s) {
    return !memcmp(cur, s->ctx, CTX_OFF) &&
           !memcmp(cur + CTX_OFF + s->len, s->ctx + CTX_OFF + s->len,
                   64u - CTX_OFF - s->len);
}

static int verify_site(uint32_t pid, uint64_t base, const struct patch_site *s) {
    uint8_t ctx[64];
    if (proc_read(pid, base + s->rva - CTX_OFF, ctx, 64))
        return -1;
    return ctx_matches_site(ctx, s) ? 1 : 0;
}

static int verify_gtavi_process(uint32_t pid, const struct patch_site sites[2],
                                uint64_t *out_base) {
    uint64_t base = 0;
    unsigned tries;
    for (tries = 1; tries <= RESOLVE_TRIES; tries++) {
        if (!eboot_base(pid, &base)) {
            int r0 = verify_site(pid, base, &sites[0]);
            if (r0 == 0)
                return 0;
            if (r0 == 1) {
                int r1 = verify_site(pid, base, &sites[1]);
                if (r1 == 0)
                    return 0;
                if (r1 == 1) {
                    *out_base = base;
                    return 1;
                }
            }
        }
        usleep(RESOLVE_USEC);
    }
    return -1;
}

static int apply_site(uint32_t pid, uint64_t base, const struct patch_site *s,
                      int *already_patched) {
    uint64_t addr = base + s->rva;
    uint8_t cur[24];
    unsigned t;
    for (t = 1; t <= WRITE_TRIES; t++) {
        if (proc_read(pid, addr, cur, s->len)) {
            logmsg("WARN", "%s try %u/%u: read failed", s->name, t, WRITE_TRIES);
        } else if (!memcmp(cur, s->patch, s->len)) {
            *already_patched = 1;
            return 0;
        } else if (proc_write(pid, addr, s->patch, s->len)) {
            logmsg("WARN", "%s try %u/%u: write rejected", s->name, t, WRITE_TRIES);
        } else if (proc_read(pid, addr, cur, s->len)) {
            logmsg("WARN", "%s try %u/%u: readback failed", s->name, t, WRITE_TRIES);
        } else if (!memcmp(cur, s->patch, s->len)) {
            return 0;
        }
        usleep(WRITE_USEC);
    }
    return -1;
}

static void update_live_globals(uint32_t pid, uint64_t base) {
    uint32_t cur_us = 0;
    uint32_t want_us = 1000000u / g_target_fps;
    uint8_t auto_lock = 0xffu;
    uint8_t buf[4];
    uint8_t floor_buf[4];

    put32le(floor_buf, 0x39aec33eu);
    proc_write(pid, base + G_MIN_FRAME_SEC_RVA, floor_buf, 4);
    proc_write(pid, base + G_TARGET_FRAME_SEC_RVA, floor_buf, 4);

    if (!g_motion_blur) {
        uint8_t zero = 0;
        proc_write(pid, base + G_MOTION_BLUR_RVA, &zero, 1);
    }

    if (proc_read(pid, base + G_TARGET_FRAMETIME_US_RVA, buf, 4))
        return;
    cur_us = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
             ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
    if (cur_us == 0 || cur_us == want_us)
        return;

    put32le(buf, want_us);
    proc_write(pid, base + G_TARGET_FRAMETIME_US_RVA, buf, 4);
    proc_write(pid, base + G_REQUESTED_FRAMELOCK_RVA, &auto_lock, 1);
}

static void trigger_fliprate_recalc(uint32_t pid, uint64_t base) {
    uint8_t auto_lock = 0xffu;
    proc_write(pid, base + G_REQUESTED_FRAMELOCK_RVA, &auto_lock, 1);
}

static void build_force120_cave(uint8_t out[sizeof(FORCE120_CAVE)], uint32_t cave_rva) {
    memcpy(out, FORCE120_CAVE, sizeof(FORCE120_CAVE));
    put32le(out + 10,   (uint32_t)((int32_t)FORCE120_SYM_RVA    - (int32_t)(cave_rva + 14u)));
    put32le(out + 0x48, (uint32_t)((int32_t)FORCE120_STATUS_RVA - (int32_t)(cave_rva + 0x50u)));
    put32le(out + 0x54, (uint32_t)((int32_t)FORCE120_STATUS_RVA - (int32_t)(cave_rva + 0x59u)));
    put32le(out + 0x5d, (uint32_t)((int32_t)FORCE120_STATUS_RVA - (int32_t)(cave_rva + 0x65u)));
}

#ifndef HOST_TEST
static int region_clean_or_matches(const uint8_t *cur, const uint8_t *want, size_t len) {
    size_t i;
    int all_zero = 1, all_cc = 1;
    if (!memcmp(cur, want, len))
        return 1;
    for (i = 0; i < len; i++) {
        if (cur[i] != 0x00) all_zero = 0;
        if (cur[i] != 0xcc) all_cc = 0;
    }
    return (all_zero || all_cc) ? 0 : -1;
}

static int patch_videoout_got(uint32_t pid, uint64_t base,
                              uint64_t fn_open, uint64_t cave_va, int *already) {
    uint64_t val = 0, readback = 0;
    uint64_t page[512];
    uint32_t off;
    size_t i;
    int patched = 0;

    if (!proc_read(pid, base + FORCE120_GOT_RVA, (uint8_t *)&val, 8)) {
        if (val == cave_va) {
            *already = 1;
            return 1;
        }
        if (val == fn_open) {
            if (!proc_write(pid, base + FORCE120_GOT_RVA, (const uint8_t *)&cave_va, 8) &&
                !proc_read(pid, base + FORCE120_GOT_RVA, (uint8_t *)&readback, 8) &&
                readback == cave_va)
                return 1;
            return -1;
        }
    }

    for (off = FORCE120_GOT_START; off < FORCE120_GOT_END; off += (uint32_t)sizeof(page)) {
        if (proc_read(pid, base + off, (uint8_t *)page, (uint32_t)sizeof(page)))
            continue;
        for (i = 0; i < 512; i++) {
            uint64_t slot_va = base + off + (uint64_t)(i * 8u);
            if (page[i] == cave_va) {
                *already = 1;
                patched++;
            } else if (page[i] == fn_open) {
                if (!proc_write(pid, slot_va, (const uint8_t *)&cave_va, 8) &&
                    !proc_read(pid, slot_va, (uint8_t *)&readback, 8) &&
                    readback == cave_va)
                    patched++;
            }
        }
    }
    return patched;
}

static int find_force120_cave(uint32_t pid, uint64_t base,
                              uint32_t *out_rva, uint8_t out_cave[sizeof(FORCE120_CAVE)],
                              int *out_st) {
    uint8_t cur[sizeof(FORCE120_CAVE)];
    uint32_t rva;

    build_force120_cave(out_cave, FORCE120_CAVE_RVA);
    if (!proc_read(pid, base + FORCE120_CAVE_RVA, cur, (uint32_t)sizeof(cur))) {
        int st = region_clean_or_matches(cur, out_cave, sizeof(cur));
        if (st >= 0) {
            *out_rva = FORCE120_CAVE_RVA;
            *out_st = st;
            return 0;
        }
    }

    for (rva = FORCE120_CAVE_START;
         rva + (uint32_t)sizeof(cur) <= FORCE120_CAVE_END;
         rva += 16u) {
        int st;
        if (rva == FORCE120_CAVE_RVA)
            continue;
        if (proc_read(pid, base + rva, cur, (uint32_t)sizeof(cur)))
            continue;
        build_force120_cave(out_cave, rva);
        st = region_clean_or_matches(cur, out_cave, sizeof(cur));
        if (st >= 0) {
            *out_rva = rva;
            *out_st = st;
            return 0;
        }
    }
    return -1;
}

static int install_force120hz(uint32_t pid, uint64_t base, int *frozen, int *already) {
    struct force120_syms syms;
    uint8_t want_cave[sizeof(FORCE120_CAVE)];
    uint8_t cur_cave[sizeof(FORCE120_CAVE)];
    uint8_t cur_syms[sizeof(syms)];
    uint8_t zero4[4] = { 0, 0, 0, 0 };
    uint32_t cave_rva = FORCE120_CAVE_RVA;
    uint64_t cave_va = 0, slot_val = 0;
    uint32_t vo_h = 0;
    unsigned tries, sym_ready_try = 0;
    int unfreezed_for_wait = 0, cave_st = -1, sym_st, got_rc;

    memset(&syms, 0, sizeof(syms));
    for (tries = 0; tries < FORCE120_SYM_TRIES; tries++) {
        vo_h = 0;
        slot_val = 0;
        if (kernel_dynlib_handle((pid_t)pid, "libSceVideoOut.sprx", &vo_h) == 0 && vo_h != 0) {
            syms.fn_open = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutOpen");
            syms.fn_is_supported = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutIsOutputSupported");
            syms.fn_configure = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutConfigureOutput");
            if (syms.fn_open && syms.fn_is_supported && syms.fn_configure) {
                if (!sym_ready_try)
                    sym_ready_try = tries + 1u;
                if (!proc_read(pid, base + FORCE120_GOT_RVA, (uint8_t *)&slot_val, 8) && slot_val != 0)
                    break;
                if (tries + 1u - sym_ready_try >= FORCE120_GOT_GRACE)
                    break;
            }
        }
        if (*frozen) {
            kill((pid_t)pid, SIGCONT);
            *frozen = 0;
            unfreezed_for_wait = 1;
        }
        if (kill((pid_t)pid, 0) != 0)
            return 0;
        usleep(FORCE120_SYM_USEC);
    }

    if (!syms.fn_open || !syms.fn_is_supported || !syms.fn_configure)
        return 0;
    if (unfreezed_for_wait && kill((pid_t)pid, SIGSTOP) == 0)
        *frozen = 1;

    if (proc_read(pid, base + FORCE120_SYM_RVA, cur_syms, (uint32_t)sizeof(cur_syms)))
        return 0;
    sym_st = region_clean_or_matches(cur_syms, (const uint8_t *)&syms, sizeof(syms));
    if (sym_st < 0 || find_force120_cave(pid, base, &cave_rva, want_cave, &cave_st) != 0)
        return 0;
    cave_va = base + cave_rva;

    if (sym_st == 0) {
        if (proc_write(pid, base + FORCE120_SYM_RVA, (const uint8_t *)&syms, (uint32_t)sizeof(syms)) ||
            proc_read(pid, base + FORCE120_SYM_RVA, cur_syms, (uint32_t)sizeof(cur_syms)) ||
            memcmp(cur_syms, &syms, sizeof(syms)))
            return 0;
    }
    if (cave_st == 0) {
        if (proc_write(pid, cave_va, want_cave, (uint32_t)sizeof(want_cave)) ||
            proc_read(pid, cave_va, cur_cave, (uint32_t)sizeof(cur_cave)) ||
            memcmp(cur_cave, want_cave, sizeof(want_cave)))
            return 0;
    }

    if (sym_st == 0 || cave_st == 0)
        proc_write(pid, base + FORCE120_STATUS_RVA, zero4, 4);

    got_rc = patch_videoout_got(pid, base, syms.fn_open, cave_va, already);
    return got_rc > 0 ? 1 : 0;
}

static uint32_t wait_force120hz_result(uint32_t pid, uint64_t base) {
    unsigned t;
    uint8_t buf[4];
    for (t = 0; t < FORCE120_WAIT_TRIES; t++) {
        uint32_t st = 0;
        if (kill((pid_t)pid, 0) != 0)
            return 0;
        if (!proc_read(pid, base + FORCE120_STATUS_RVA, buf, 4)) {
            st = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
                 ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
            if (st == 1u || st == 2u)
                return st;
        }
        usleep(FORCE120_WAIT_USEC);
    }
    return 0;
}

static uint32_t g_fg_cave_rva = 0u;

static int patch_fg_blob_cave_rva(uint8_t *blob, size_t len, uint32_t cave_rva) {
    uint8_t pat[4], rep[4];
    size_t i;
    int patched = 0;
    put32le(pat, FG_RT_CAVE_MAGIC);
    put32le(rep, cave_rva);
    for (i = 0; i + 4u <= len; i++) {
        if (!memcmp(blob + i, pat, 4u)) {
            memcpy(blob + i, rep, 4u);
            patched++;
            i += 3u;
        }
    }
    return patched;
}

static int find_clean_fg_cave(uint32_t pid, uint64_t base, size_t blob_sz, uint32_t *out_rva) {
    uint8_t tail[FG_RT_CAVE_END_RVA - FG_RT_CAVE_MIN_RVA];
    size_t tail_sz = sizeof(tail);
    size_t off;
    if (blob_sz > tail_sz || proc_read(pid, base + FG_RT_CAVE_MIN_RVA, tail, (uint32_t)tail_sz))
        return 0;
    off = (tail_sz - blob_sz) & ~(size_t)0x3fu;
    for (;;) {
        size_t j;
        int clean = 1;
        for (j = 0; j < blob_sz; j++) {
            uint8_t b = tail[off + j];
            if (b != 0x00 && b != 0x90 && b != 0xcc) {
                clean = 0;
                break;
            }
        }
        if (clean) {
            *out_rva = FG_RT_CAVE_MIN_RVA + (uint32_t)off;
            return 1;
        }
        if (off < 0x40u)
            break;
        off -= 0x40u;
    }
    return 0;
}

static int install_fg_runtime(uint32_t pid, uint64_t base, int *frozen, int *already) {
    struct fg_rt_syms syms;
    struct fg_rt_ctx zero_ctx;
    uint8_t cur_syms[sizeof(syms)];
    uint8_t blob[sizeof(FG_RUNTIME_BLOB)];
    uint8_t cur_blob[sizeof(FG_RUNTIME_BLOB)];
    uint32_t vo_h = 0, kern_h = 0, cave_rva = 0u;
    uint64_t cave_va = 0, hook_reg = 0, hook_flip = 0, cur_reg = 0, cur_flip = 0, rb = 0;
    unsigned tries;
    int unfreezed = 0, sym_st;
    uint32_t out_w = (g_output_res == 1440u) ? 2560u : ((g_output_res == 1080u) ? 1920u : 3840u);
    uint32_t out_h = (g_output_res == 1440u) ? 1440u : ((g_output_res == 1080u) ? 1080u : 2160u);

    g_fg_cave_rva = 0u;
    memset(&syms, 0, sizeof(syms));
    syms.magic = FG_CTX_MAGIC;
    syms.flags = 15u;
    syms.base = base;
    syms.fn_taa2u_exec = base + TAA2U_EXEC_RVA;
    syms.fn_pssr_exec = base + PSSR_EXEC_RVA;
    syms.out_w = out_w;
    syms.out_h = out_h;
    syms.inv_out_w_bits = float_bits(1.0f / (float)out_w);
    syms.inv_out_h_bits = float_bits(1.0f / (float)out_h);
    syms.half_out_w_bits = float_bits(0.5f * (float)out_w);
    syms.half_out_h_bits = float_bits(0.5f * (float)out_h);

    for (tries = 0; tries < FORCE120_SYM_TRIES; tries++) {
        vo_h = 0;
        if (kernel_dynlib_handle((pid_t)pid, "libSceVideoOut.sprx", &vo_h) == 0 && vo_h != 0) {
            syms.fn_reg_bufs2 = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutRegisterBuffers2");
            syms.fn_submit_flip = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutSubmitFlip");
            syms.fn_get_flip_st = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutGetFlipStatus");
            syms.fn_set_flip_rate = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, vo_h, "sceVideoOutSetFlipRate");
            if (syms.fn_reg_bufs2 && syms.fn_submit_flip &&
                !proc_read(pid, base + VO_REG_BUFS2_GOT_RVA, (uint8_t *)&cur_reg, 8) &&
                cur_reg != 0)
                break;
        }
        if (*frozen) {
            kill((pid_t)pid, SIGCONT);
            *frozen = 0;
            unfreezed = 1;
        }
        if (kill((pid_t)pid, 0) != 0)
            return 0;
        usleep(FORCE120_SYM_USEC);
    }

    if (!syms.fn_reg_bufs2 || !syms.fn_submit_flip)
        return 0;
    if (unfreezed && kill((pid_t)pid, SIGSTOP) == 0)
        *frozen = 1;

    proc_read(pid, base + VO_SUBMIT_FLIP_GOT_RVA, (uint8_t *)&cur_flip, 8);
    if (cur_reg >= base + FG_RT_CAVE_MIN_RVA && cur_reg < base + FG_RT_CAVE_END_RVA &&
        cur_flip == cur_reg + FG_ENTRY_SUBMIT_FLIP) {
        g_fg_cave_rva = (uint32_t)(cur_reg - base);
        *already = 1;
        return 1;
    }

    if (kernel_dynlib_handle((pid_t)pid, "libkernel.sprx", &kern_h) == 0 && kern_h != 0) {
        syms.fn_alloc_dmem = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, kern_h, "sceKernelAllocateDirectMemory");
        syms.fn_map_dmem = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, kern_h, "sceKernelMapDirectMemory");
        syms.fn_dmem_size = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, kern_h, "sceKernelGetDirectMemorySize");
        syms.fn_proc_time_us = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, kern_h, "sceKernelGetProcessTime");
        syms.fn_pth_create = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, kern_h, "scePthreadCreate");
        syms.fn_usleep = (uint64_t)kernel_dynlib_dlsym((pid_t)pid, kern_h, "sceKernelUsleep");
        memcpy(syms.thr_name, "fg_pace", 8);
    }
    proc_read(pid, base + AGC_COMPUTE_GOT_RVA, (uint8_t *)&syms.fn_agc_compute, 8);
    {
#include "fg_shader_blob.h"
        if (sizeof(FG_SHADER_BLOB) <= sizeof(syms.shader_code)) {
            syms.shader_size = (uint32_t)sizeof(FG_SHADER_BLOB);
            memcpy(syms.shader_code, FG_SHADER_BLOB, sizeof(FG_SHADER_BLOB));
        }
    }

    if (proc_read(pid, base + FG_RT_SYMS_RVA, cur_syms, (uint32_t)sizeof(cur_syms)))
        return 0;
    sym_st = region_clean_or_matches(cur_syms, (const uint8_t *)&syms, sizeof(syms));
    if (sym_st < 0 || !find_clean_fg_cave(pid, base, sizeof(blob), &cave_rva))
        return 0;

    memcpy(blob, FG_RUNTIME_BLOB, sizeof(blob));
    if (patch_fg_blob_cave_rva(blob, sizeof(blob), cave_rva) <= 0)
        return 0;

    cave_va = base + cave_rva;
    hook_reg = cave_va + FG_ENTRY_REG_BUFS2;
    hook_flip = cave_va + FG_ENTRY_SUBMIT_FLIP;

    if (sym_st == 0) {
        if (proc_write(pid, base + FG_RT_SYMS_RVA, (const uint8_t *)&syms, (uint32_t)sizeof(syms)) ||
            proc_read(pid, base + FG_RT_SYMS_RVA, cur_syms, (uint32_t)sizeof(cur_syms)) ||
            memcmp(cur_syms, &syms, sizeof(syms)))
            return 0;
    }
    memset(&zero_ctx, 0, sizeof(zero_ctx));
    proc_write(pid, base + FG_RT_CTX_RVA, (const uint8_t *)&zero_ctx, (uint32_t)sizeof(zero_ctx));

    if (proc_write(pid, cave_va, blob, (uint32_t)sizeof(blob)) ||
        proc_read(pid, cave_va, cur_blob, (uint32_t)sizeof(cur_blob)) ||
        memcmp(cur_blob, blob, sizeof(blob)))
        return 0;

    if (cur_reg == syms.fn_reg_bufs2) {
        if (proc_write(pid, base + VO_REG_BUFS2_GOT_RVA, (const uint8_t *)&hook_reg, 8) ||
            proc_read(pid, base + VO_REG_BUFS2_GOT_RVA, (uint8_t *)&rb, 8) || rb != hook_reg)
            return 0;
    }
    if (cur_flip == syms.fn_submit_flip) {
        if (proc_write(pid, base + VO_SUBMIT_FLIP_GOT_RVA, (const uint8_t *)&hook_flip, 8) ||
            proc_read(pid, base + VO_SUBMIT_FLIP_GOT_RVA, (uint8_t *)&rb, 8) || rb != hook_flip)
            return 0;
    }
    if (syms.fn_set_flip_rate) {
        uint64_t cur_sfr = 0;
        uint64_t hook_sfr = cave_va + FG_ENTRY_SET_FLIP_RATE;
        if (!proc_read(pid, base + VO_SET_FLIP_RATE_GOT_RVA, (uint8_t *)&cur_sfr, 8) &&
            cur_sfr == syms.fn_set_flip_rate)
            proc_write(pid, base + VO_SET_FLIP_RATE_GOT_RVA, (const uint8_t *)&hook_sfr, 8);
    }

    g_fg_cave_rva = cave_rva;
    return 1;
}

static void hook_fg_rt_upscalers(uint32_t pid, uint64_t base) {
    uint64_t cave_va = base + g_fg_cave_rva;
    uint64_t hook_taa = cave_va + FG_ENTRY_TAA2U_EXEC;
    uint64_t hook_pssr = cave_va + FG_ENTRY_PSSR_EXEC;
    uint64_t cur_taa = 0, cur_pssr = 0;
    unsigned t;

    if (!g_fg_cave_rva)
        return;

    for (t = 0; t < FG_RT_REL_TRIES; t++) {
        if (kill((pid_t)pid, 0) != 0)
            return;
        if (!proc_read(pid, base + TAA2U_EXEC_VTABLE_RVA, (uint8_t *)&cur_taa, 8) &&
            !proc_read(pid, base + PSSR_EXEC_VTABLE_RVA, (uint8_t *)&cur_pssr, 8) &&
            cur_taa != 0 && cur_pssr != 0)
            break;
        usleep(FG_RT_REL_USEC);
    }

    if (cur_taa == base + TAA2U_EXEC_RVA)
        proc_write(pid, base + TAA2U_EXEC_VTABLE_RVA, (const uint8_t *)&hook_taa, 8);
    if (cur_pssr == base + PSSR_EXEC_RVA)
        proc_write(pid, base + PSSR_EXEC_VTABLE_RVA, (const uint8_t *)&hook_pssr, 8);
}

static void wait_and_dump_fg_runtime(uint32_t pid, uint64_t base) {
    struct fg_rt_ctx ctx;
    unsigned t;
    memset(&ctx, 0, sizeof(ctx));
    for (t = 0; t < FG_RT_WAIT_TRIES * 2u; t++) {
        if (kill((pid_t)pid, 0) != 0)
            break;
        if (!proc_read(pid, base + FG_RT_CTX_RVA, (uint8_t *)&ctx, (uint32_t)sizeof(ctx)) &&
            ctx.exec_count >= 920u)
            break;
        usleep(FG_RT_WAIT_USEC);
    }
    logmsg("OK", "fg_rt: cave=0x%x flips=%u execs=%u fg_flips=%u skips=%u",
           g_fg_cave_rva, ctx.flip_count, ctx.exec_count, ctx.fg_flip_cnt, ctx.fg_skip_cnt);
}
#else
static int install_force120hz(uint32_t pid, uint64_t base, int *frozen, int *already) {
    (void)pid; (void)base; (void)frozen; (void)already; (void)FORCE120_CAVE;
    return 0;
}
static uint32_t wait_force120hz_result(uint32_t pid, uint64_t base) {
    (void)pid; (void)base;
    return 0;
}
static int install_fg_runtime(uint32_t pid, uint64_t base, int *frozen, int *already) {
    (void)pid; (void)base; (void)frozen; (void)already;
    return 0;
}
static void hook_fg_rt_upscalers(uint32_t pid, uint64_t base) {
    (void)pid; (void)base;
}
static void wait_and_dump_fg_runtime(uint32_t pid, uint64_t base) {
    (void)pid; (void)base;
}
#endif

/* ----------------------------------------------------- VI-Patch subsystems */

static uint32_t joaat_lower(const char *s) {
    uint32_t h = 0;
    for (; *s; s++) {
        uint8_t c = (uint8_t)*s;
        if (c >= 'A' && c <= 'Z') c |= 0x20;
        h += c; h += h << 10; h ^= h >> 6;
    }
    h += h << 3; h ^= h >> 11;
    return h + (h << 15);
}

static uint64_t vip_settings_obj(uint32_t pid, uint64_t base) {
    uint8_t b[8];
    uint64_t p = 0, o = 0;
    if (proc_read(pid, base + VIP_SETTINGS_PTR, b, 8)) return 0;
    memcpy(&p, b, 8);
    if (!p || proc_read(pid, p + 8, b, 8)) return 0;
    memcpy(&o, b, 8);
    return o;
}

static int vip_row_here(uint32_t pid, uint64_t base, uint32_t rva, uint32_t key) {
    uint8_t b[4];
    uint32_t w = 0;
    if (proc_read(pid, base + rva, b, 4)) return 0;
    memcpy(&w, b, 4);
    return w == key;
}

static void vip_req_u32(uint32_t pid, uint64_t base, uint32_t rva, uint32_t val) {
    uint8_t b[4];
    put32le(b, val);
    proc_write(pid, base + rva, b, 4);
}

static const char *const VIP_WX_NAMES[17] = {
    "am_sunny", "am_clear", "am_scattered_clouds", "am_clouds", "am_overcast",
    "am_haze", "am_misty", "am_fog", "am_drizzle", "am_shower", "am_rain",
    "am_heavyrain", "am_thunder_storm", "am_tropical_storm", "am_hurricane",
    "hail", "sandstorm"
};
static const uint8_t VIP_WX_IDX[17] = {
    0x15, 0x13, 0x1a, 0x1b, 0x1f, 0x20, 0x16, 0x18, 0x28, 0x25, 0x24, 0x23,
    0x2b, 0x2c, 0x2d, 0x0d, 0x0e
};
static uint32_t g_vip_wx_last = 0, g_vip_td_last = 0;
static int64_t g_vip_wx_next = 0;

static int vip_find_weather_index(uint32_t pid, uint64_t base, int v) {
    uint8_t b[8];
    uint32_t n = 0, h = joaat_lower(VIP_WX_NAMES[v - 1]), x = 0;
    uint64_t arr = 0;
    if (!proc_read(pid, base + VIP_WX_OBJ, b, 4) &&
        !proc_read(pid, base + VIP_WX_OBJ + 0x38u, b, 8)) {
        memcpy(&n, b, 4);
        memcpy(&arr, b, 8);
        if (arr && n > 0 && n < 1024) {
            uint32_t i;
            for (i = 0; i < n; i++) {
                if (!proc_read(pid, arr + (uint64_t)i * 0x38u, b, 4)) {
                    memcpy(&x, b, 4);
                    if (x == h) return (int)i;
                }
            }
        }
    }
    return VIP_WX_IDX[v - 1] < n ? (int)VIP_WX_IDX[v - 1] : -1;
}

static void vip_weather_time_tick(uint32_t pid, uint64_t base) {
    uint64_t obj;
    uint8_t b[4];
    if (!g_vip_menu_rows) return;
    obj = vip_settings_obj(pid, base);
    if (!obj) return;

    if (vip_row_here(pid, base, 0xAB98BFCu, 0x98c00bc0u) &&
        !proc_read(pid, obj + 0xC70u, b, 4)) {
        float f = 0.0f;
        uint32_t v;
        memcpy(&f, b, 4);
        v = f < 0.5f ? 0u : (f > 16.5f ? 17u : (uint32_t)(f + 0.5f));
        if (v == 0u) {
            if (g_vip_wx_last)
                vip_req_u32(pid, base, VIP_RQ_WEATHER, 0xFFFFFFFFu);
            g_vip_wx_last = 0u;
        } else {
            int idx = vip_find_weather_index(pid, base, (int)v);
            if (idx >= 0 && (v != g_vip_wx_last || now_ms() >= g_vip_wx_next)) {
                vip_req_u32(pid, base, VIP_RQ_WEATHER, (uint32_t)idx + 1u);
                g_vip_wx_next = now_ms() + 2000;
                g_vip_wx_last = v;
            }
        }
    }

    if (vip_row_here(pid, base, 0xAB98B04u, 0xb801f56cu) &&
        !proc_read(pid, obj + 0x854u, b, 4)) {
        uint32_t v = 0;
        memcpy(&v, b, 4);
        if (v > 24u) v = 24u;
        if (v > 0u && v != g_vip_td_last) {
            uint32_t h = v % 24u;
            vip_req_u32(pid, base, VIP_RQ_TIME, h + 1u);
            g_vip_td_last = v;
        }
    }
}

static float g_vip_mb_save[2];
static int g_vip_mb_saved = 0;

static void vip_postfx_tick(uint32_t pid, uint64_t base) {
    uint8_t b[8];
    float f[2];
    if (!g_vip_postfx) return;
    if (proc_read(pid, base + VIP_MB_STR, b, 8)) return;
    memcpy(f, b, 8);
    if (!g_motion_blur) {
        if (f[0] != 0.0f || f[1] != 0.0f) {
            if (!g_vip_mb_saved) {
                memcpy(g_vip_mb_save, f, 8);
                g_vip_mb_saved = 1;
            }
            memset(b, 0, 8);
            proc_write(pid, base + VIP_MB_STR, b, 8);
        }
    } else if (g_vip_mb_saved && f[0] == 0.0f && f[1] == 0.0f) {
        float d[2] = { 0.2f, 0.2f };
        memcpy(b, g_vip_mb_saved ? g_vip_mb_save : d, 8);
        proc_write(pid, base + VIP_MB_STR, b, 8);
        g_vip_mb_saved = 0;
    }
}

static int g_vip_last_tp = -1, g_vip_last_fp = -1;

static void vip_fov_tick(uint32_t pid, uint64_t base) {
    FILE *f;
    int tp = 100, fp = 100;
    uint8_t b[4];
    if (!g_vip_camera_fov) return;
    f = fopen(VIP_DIR "/fov.txt", "r");
    if (f) {
        char ln[128];
        while (fgets(ln, sizeof(ln), f)) {
            char *k = ln;
            while (*k == ' ' || *k == '	') k++;
            if (*k == '#') continue;
            if (!strncmp(k, "fov=", 4)) {
                int v = atoi(k + 4);
                if (v >= 30 && v <= 400) tp = v;
            }
        }
        fclose(f);
    }
    if (g_vip_menu_rows && vip_row_here(pid, base, 0x9EC9780u, joaat_lower("vip_fp_fov"))) {
        uint32_t rv = 0;
        if (!proc_read(pid, base + 0xE7C7D24u, b, 4)) {
            memcpy(&rv, b, 4);
            if (rv > 0u && rv <= 74u)
                fp = (int)(30u + 5u * rv);
        }
    }
    if (tp != g_vip_last_tp || fp != g_vip_last_fp) {
        put32le(b, (uint32_t)tp);
        proc_write(pid, base + VIP_FOV_S, b, 4);
        put32le(b, (uint32_t)fp);
        proc_write(pid, base + VIP_FOV_SFP, b, 4);
        g_vip_last_tp = tp;
        g_vip_last_fp = fp;
    }
}

struct vip_gyset {
    uint32_t mode;
    float sens_yaw, sens_pitch, dz, smooth;
};

static void vip_gyro_tick(uint32_t pid, uint64_t base) {
    FILE *f;
    float sens = 1.0f, pitch = 1.0f, dz = 0.01f, sm = 0.0f;
    int inv_x = 0, inv_y = 0, mode = 1;
    struct vip_gyset gs;
    uint8_t b[4];
    if (!g_vip_gyro) return;

    f = fopen(VIP_DIR "/gyro.txt", "r");
    if (f) {
        char ln[160];
        while (fgets(ln, sizeof(ln), f)) {
            char *k = ln;
            while (*k == ' ' || *k == '	') k++;
            if (*k == '#' || !strchr(k, '=')) continue;
            float v = (float)atof(strchr(k, '=') + 1);
            if (!strncmp(k, "sensitivity=", 12) && v > 0.0f)
                sens = v < 0.1f ? 0.1f : (v > 10.0f ? 10.0f : v);
            else if (!strncmp(k, "pitch=", 6) && v > 0.0f)
                pitch = v > 10.0f ? 10.0f : v;
            else if (!strncmp(k, "invert_x=", 9))
                inv_x = (v != 0.0f);
            else if (!strncmp(k, "invert_y=", 9))
                inv_y = (v != 0.0f);
            else if (!strncmp(k, "deadzone=", 9) && v >= 0.0f)
                dz = v > 0.5f ? 0.5f : v;
            else if (!strncmp(k, "smoothing=", 10) && v >= 0.0f)
                sm = v > 1.0f ? 1.0f : v;
            else if (!strncmp(k, "mode=", 5) && (v == 1.0f || v == 2.0f))
                mode = (int)v;
        }
        fclose(f);
    }

    gs.mode = (uint32_t)mode;
    gs.sens_yaw = inv_x ? -sens : sens;
    gs.sens_pitch = (inv_y ? -sens : sens) * pitch;
    gs.dz = dz;
    gs.smooth = sm;
    proc_write(pid, base + VIP_GY_S + 0x20u, (const uint8_t *)&gs, (uint32_t)sizeof(gs));
    put32le(b, 0u);
    proc_write(pid, base + VIP_GY_S + 0x4Cu, b, 4);
}

struct vip_fcst {
    uint32_t on, prev, npad, ncam, ncamon, supp;
    float yaw, pitch, pos[4], right[4], fwd[4], up[4], speed, look;
    uint32_t ntog;
};
static int g_vip_fc_init = 0;
static float g_vip_fc_speed = 5.0f, g_vip_fc_look = 2.0f;

static void vip_freecam_tick(uint32_t pid, uint64_t base) {
    struct vip_fcst st;
    if (!g_vip_freecam) return;
    if (proc_read(pid, base + VIP_FC_S, (uint8_t *)&st, (uint32_t)sizeof(st))) return;
    if (!g_vip_fc_init) {
        FILE *f = fopen(VIP_DIR "/freecam.txt", "r");
        if (f) {
            char ln[128];
            while (fgets(ln, sizeof(ln), f)) {
                float v = (float)atof(strchr(ln, '=') ? strchr(ln, '=') + 1 : "0");
                if (!strncmp(ln, "speed=", 6) && v > 0.0f)
                    g_vip_fc_speed = v < 0.25f ? 0.25f : (v > 128.0f ? 128.0f : v);
                else if (!strncmp(ln, "look=", 5) && v > 0.0f)
                    g_vip_fc_look = v > 20.0f ? 20.0f : v;
            }
            fclose(f);
        }
        proc_write(pid, base + VIP_FC_S + (uint32_t)offsetof(struct vip_fcst, speed),
                   (const uint8_t *)&g_vip_fc_speed, 4);
        proc_write(pid, base + VIP_FC_S + (uint32_t)offsetof(struct vip_fcst, look),
                   (const uint8_t *)&g_vip_fc_look, 4);
        g_vip_fc_init = 1;
    } else if (st.speed > 0.0f && st.speed != g_vip_fc_speed) {
        FILE *f;
        g_vip_fc_speed = st.speed;
        f = fopen(VIP_DIR "/freecam.txt", "w");
        if (f) {
            fprintf(f, "speed=%.2f\nlook=%.2f\n", (double)g_vip_fc_speed, (double)g_vip_fc_look);
            fclose(f);
        }
    }
}

static int g_vip_rc_play = 0;
static uint32_t g_vip_pad_last = 0;

static void vip_radio_send_cmd(const char *cmd) {
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    struct sockaddr_in a;
    if (s < 0) return;
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_port = htons(9112);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sendto(s, cmd, strlen(cmd), 0, (struct sockaddr *)&a, sizeof(a));
    close(s);
}

static void vip_radio_tick(uint32_t pid, uint64_t base) {
    uint8_t b[8];
    uint64_t obj = 0, veh = 0, cur = 0;
    uint8_t on = 0;
    uint32_t h = 0;
    if (!g_vip_radio) return;

    if (!proc_read(pid, base + VIP_PAD0_HELD, b, 4)) {
        memcpy(&h, b, 4);
        if ((h & 0x2200u) == 0x2200u && (g_vip_pad_last & 0x2200u) != 0x2200u)
            vip_radio_send_cmd("next");
        if ((h & 0x8200u) == 0x8200u && (g_vip_pad_last & 0x8200u) != 0x8200u)
            vip_radio_send_cmd("prev");
        g_vip_pad_last = h;
    }

    if (!proc_read(pid, base + 0xDCEC6C0u, b, 8)) {
        memcpy(&obj, b, 8);
        if (obj) {
            proc_read(pid, obj + 0xF98u, b, 8); memcpy(&veh, b, 8);
            proc_read(pid, obj + 0xF68u, b, 8); memcpy(&cur, b, 8);
            proc_read(pid, obj + 0x1008u, &on, 1);
            int want = (veh != 0 && cur == base + VIP_RC_CLONE && on == 1);
            if (want != g_vip_rc_play) {
                vip_radio_send_cmd(want ? "resume" : "pause");
                g_vip_rc_play = want;
            }
        }
    }
}

static void vip_session_tick(uint32_t pid, uint64_t base) {
    (void)g_vip_char_swap;
    (void)g_vip_hidden_set;
    vip_weather_time_tick(pid, base);
    vip_postfx_tick(pid, base);
    vip_fov_tick(pid, base);
    vip_gyro_tick(pid, base);
    vip_freecam_tick(pid, base);
    vip_radio_tick(pid, base);
}

static int is_skipped_pid(const uint32_t *skipped, unsigned n, uint32_t pid) {
    unsigned i;
    for (i = 0; i < n; i++)
        if (skipped[i] == pid)
            return 1;
    return 0;
}

static void add_skipped_pid(uint32_t *skipped, unsigned *n, uint32_t pid) {
    if (*n < MAX_EBOOTS && !is_skipped_pid(skipped, *n, pid))
        skipped[(*n)++] = pid;
}

static int is_wanted_title(const char *tid) {
    size_t i;
    for (i = 0; i < sizeof(WANT_TITLE_IDS) / sizeof(WANT_TITLE_IDS[0]); i++)
        if (!strcmp(tid, WANT_TITLE_IDS[i]))
            return 1;
    return 0;
}

static int finish(int code) {
    if (g_lock >= 0) close(g_lock);
    if (g_log) fclose(g_log);
    return code;
}

struct patch_bundle {
    struct patch_site fps[2];
    struct patch_site timestep;
    struct patch_site timestep2;
    struct patch_site taa2u;
    struct patch_site pssr;
    struct patch_site hz[6];
    struct patch_site out[3];
    struct patch_site pro_rt_half[4];
    struct patch_site close_fix;
    struct patch_site weather_fix;
    struct patch_site pro_taa2u;
    struct patch_site low_shadows;
    struct patch_site low_shadows2;
    struct patch_site rt_shadows[2];
    struct patch_site low_reflections;
    struct patch_site low_vol[2];
    struct patch_site lod_scale;
    struct patch_site low_bvh;
    struct patch_site motion_blur[2];
};

static int is_site_patched(uint32_t pid, uint64_t base, const struct patch_site *s) {
    uint8_t cur[24];
    if (proc_read(pid, base + s->rva, cur, s->len))
        return 0;
    return !memcmp(cur, s->patch, s->len);
}

static int apply_site_group(uint32_t pid, uint64_t base,
                            const struct patch_site *sites, unsigned n,
                            const char *group_name, int *all_already) {
    unsigned i;
    int all_alr = 1, any_already = 0;
    for (i = 0; i < n; i++) {
        if (is_site_patched(pid, base, &sites[i])) any_already = 1;
        else all_alr = 0;
    }
    if (all_alr) {
        *all_already = 1;
        return 1;
    }
    if (!any_already) {
        for (i = 0; i < n; i++) {
            if (verify_site(pid, base, &sites[i]) != 1) {
                logmsg("WARN", "%s context mismatch (%s)", group_name, sites[i].name);
                return 0;
            }
        }
    }
    for (i = 0; i < n; i++) {
        int dummy = 0;
        if (apply_site(pid, base, &sites[i], &dummy))
            return 0;
    }
    *all_already = 0;
    return 1;
}

static void apply_optional_site(uint32_t pid, uint64_t base,
                                const struct patch_site *s, int *already) {
    if (verify_site(pid, base, s) == 1)
        apply_site(pid, base, s, already);
}

static void format_opt_flags(char *buf, size_t sz, int hz_active) {
    size_t len = 0;
    buf[0] = '\0';
    if (hz_active < 0) {
        if (g_refresh_hz == REFRESH_HZ_AUTO) len += (size_t)snprintf(buf + len, sz - len, ", 120Hz Auto");
        else if (g_refresh_hz == REFRESH_HZ_120) len += (size_t)snprintf(buf + len, sz - len, ", 120Hz");
    } else if (hz_active == 1) {
        len += (size_t)snprintf(buf + len, sz - len, ", 120Hz");
    } else if (g_refresh_hz != REFRESH_HZ_60) {
        len += (size_t)snprintf(buf + len, sz - len, ", 60Hz");
    }
    if (g_output_res == 1440 || g_output_res == 1080)
        len += (size_t)snprintf(buf + len, sz - len, ", Out %up", g_output_res);
    if (g_pro_rt_half) len += (size_t)snprintf(buf + len, sz - len, ", Pro RT Half");
    if (g_pro_taa2u) len += (size_t)snprintf(buf + len, sz - len, ", TAA2U");
    if (g_low_shadows) len += (size_t)snprintf(buf + len, sz - len, ", LowShad%u", g_low_shadows);
    if (g_low_reflections) len += (size_t)snprintf(buf + len, sz - len, ", LowRefl");
    if (g_low_volumetric) len += (size_t)snprintf(buf + len, sz - len, ", LowVol");
    if (g_lod_scale) len += (size_t)snprintf(buf + len, sz - len, ", LOD %u%%", g_lod_scale);
    if (g_low_bvh) len += (size_t)snprintf(buf + len, sz - len, ", LowBVH");
    if (!g_motion_blur) len += (size_t)snprintf(buf + len, sz - len, ", NoMB");
    if (g_base_highres) len += (size_t)snprintf(buf + len, sz - len, ", BaseHR");
    if (g_fg_probe) len += (size_t)snprintf(buf + len, sz - len, ", FrameGen");
    if (g_weather_fix) len += (size_t)snprintf(buf + len, sz - len, ", WeatherFix");
    if (g_vip_menu_rows || g_vip_postfx || g_vip_camera_fov || g_vip_gyro ||
        g_vip_freecam || g_vip_char_swap || g_vip_hidden_set || g_vip_radio)
        len += (size_t)snprintf(buf + len, sz - len, ", VIP-Patch");
}

static uint32_t heap_pages_for(uint32_t w, uint32_t h) {
    double mb = 340.8 * ((double)w * (double)h / 1e6) - 385.5 + HEAP_MARGIN_MB;
    return (uint32_t)(mb * 16.0) + 1u;
}

static void compute_resolution(void) {
    uint32_t ow = 3840u, oh = 2160u;
    int h0, d, k, step_down = 0;

    g_scale = 0.0f;
    g_res_w = g_res_h = 0;
    g_heap_pages = 0;
    if (g_res_pct == 0)
        return;
    if (g_output_res == 1440) { ow = 2560u; oh = 1440u; }
    if (g_output_res == 1080) { ow = 1920u; oh = 1080u; }

    h0 = (int)(oh * g_res_pct / 100u) & ~3;
    for (;;) {
        for (k = 0; k <= 40; k++) {
            int h;
            d = step_down ? -4 * k : (k ? (((k + 1) / 2) * 4 * ((k & 1) ? 1 : -1)) : 0);
            h = h0 + d;
            volatile float s, fw, fh;
            uint32_t w2, h2;
            if (h < 64) continue;
            s = ((float)h + 0.25f) / (float)oh;
            fw = (float)ow * s;
            fh = (float)oh * s;
            w2 = (uint32_t)fw;
            h2 = (uint32_t)fh;
            if ((w2 & 3u) || h2 != (uint32_t)h) continue;
            g_scale = s;
            g_res_w = w2;
            g_res_h = h2;
            break;
        }
        if (!g_scale) {
            g_scale = (float)g_res_pct / 100.0f;
            g_res_w = (uint32_t)((float)ow * g_scale);
            g_res_h = (uint32_t)((float)oh * g_scale);
            return;
        }
        if (!g_pro_highres || g_output_res != 0)
            return;
        g_heap_pages = heap_pages_for(g_res_w, g_res_h);
        if (g_heap_pages <= HEAP_PAGES_STOCK) {
            g_heap_pages = 0;
            return;
        }
        if (g_heap_pages <= HEAP_PAGES_MAX)
            return;
        h0 = (int)g_res_h - 4;
        step_down = 1;
        g_scale = 0.0f;
    }
}

static void build_patches(struct patch_bundle *b) {
    memset(b, 0, sizeof(*b));
    compute_resolution();

    b->fps[0].name = "fps_writer1"; b->fps[0].rva = SITE1_RVA; b->fps[0].len = SITE1_LEN; b->fps[0].ctx = SITE1_CTX;
    b->fps[0].patch[0] = 0xb8; put32le(b->fps[0].patch + 1, g_target_fps); b->fps[0].patch[5] = 0x90;

    b->fps[1].name = "fps_writer2"; b->fps[1].rva = SITE2_RVA; b->fps[1].len = SITE2_LEN; b->fps[1].ctx = SITE2_CTX;
    b->fps[1].patch[0] = 0xb8; put32le(b->fps[1].patch + 1, g_target_fps); b->fps[1].patch[5] = 0x66; b->fps[1].patch[6] = 0x90;

    b->timestep.name = "fwtimer_floor"; b->timestep.rva = TIMESTEP_RVA; b->timestep.len = TIMESTEP_LEN; b->timestep.ctx = TIMESTEP_CTX;
    b->timestep.patch[0] = 0xb8; put32le(b->timestep.patch + 1, 3000u); b->timestep.patch[5] = 0x90;

    b->timestep2.name = "fwtimer_floor2"; b->timestep2.rva = TIMESTEP2_RVA; b->timestep2.len = TIMESTEP2_LEN; b->timestep2.ctx = TIMESTEP2_CTX;
    memset(b->timestep2.patch, 0x90, TIMESTEP2_LEN);

    b->taa2u.name = "taa2u_scale"; b->taa2u.rva = TAA2U_RVA; b->taa2u.len = TAA2U_LEN; b->taa2u.ctx = TAA2U_CTX;
    if (g_res_pct > 0) {
        static const uint8_t store_ret[13] = {
            0x89,0x87,0x90,0x00,0x00,0x00,
            0x89,0x87,0x94,0x00,0x00,0x00,
            0xc3
        };
        b->taa2u.patch[0] = 0xb8;
        put32le(b->taa2u.patch + 1, float_bits(g_scale));
        memcpy(b->taa2u.patch + 5, store_ret, sizeof(store_ret));
    }

    b->pssr.name = "pssr_scale"; b->pssr.rva = PSSR_RVA; b->pssr.len = PSSR_LEN; b->pssr.ctx = PSSR_CTX;
    if (g_res_pct > 0) {
        static const uint8_t movd_jmp[6] = { 0xc5,0xf9,0x6e,0xc0,0xeb,0x37 };
        b->pssr.patch[0] = 0xb8;
        put32le(b->pssr.patch + 1, float_bits(g_scale));
        memcpy(b->pssr.patch + 5, movd_jmp, sizeof(movd_jmp));
    }

    b->hz[0].name = "hz1_div"; b->hz[0].rva = HZ1_A_RVA; b->hz[0].len = 1; b->hz[0].ctx = HZ1_A_CTX; b->hz[0].patch[0] = 0x78;
    b->hz[1].name = "hz1_cmp"; b->hz[1].rva = HZ1_B_RVA; b->hz[1].len = 1; b->hz[1].ctx = HZ1_B_CTX; b->hz[1].patch[0] = 0x79;
    b->hz[2].name = "hz2_div"; b->hz[2].rva = HZ2_A_RVA; b->hz[2].len = 1; b->hz[2].ctx = HZ2_A_CTX; b->hz[2].patch[0] = 0x78;
    b->hz[3].name = "hz2_cmp"; b->hz[3].rva = HZ2_B_RVA; b->hz[3].len = 1; b->hz[3].ctx = HZ2_B_CTX; b->hz[3].patch[0] = 0x79;
    b->hz[4].name = "hz3_div"; b->hz[4].rva = HZ3_A_RVA; b->hz[4].len = 1; b->hz[4].ctx = HZ3_A_CTX; b->hz[4].patch[0] = 0x78;
    b->hz[5].name = "hz3_cmp"; b->hz[5].rva = HZ3_B_RVA; b->hz[5].len = 1; b->hz[5].ctx = HZ3_B_CTX; b->hz[5].patch[0] = 0x79;

    if (g_output_res == 1440 || g_output_res == 1080) {
        uint32_t out_w = (g_output_res == 1440) ? 2560u : 1920u;
        uint32_t out_h = g_output_res;
        b->out[0].name = "out_width"; b->out[0].rva = OUT_W_RVA; b->out[0].len = OUT_LEN; b->out[0].ctx = OUT_W_CTX;
        b->out[0].patch[0] = 0xb8; put32le(b->out[0].patch + 1, out_w); b->out[0].patch[5] = 0x90;

        b->out[1].name = "out_height1"; b->out[1].rva = OUT_H1_RVA; b->out[1].len = OUT_LEN; b->out[1].ctx = OUT_H1_CTX;
        b->out[1].patch[0] = 0xb8; put32le(b->out[1].patch + 1, out_h); b->out[1].patch[5] = 0x90;

        b->out[2].name = "out_height2"; b->out[2].rva = OUT_H2_RVA; b->out[2].len = OUT_LEN; b->out[2].ctx = OUT_H2_CTX;
        b->out[2].patch[0] = 0xb9; put32le(b->out[2].patch + 1, out_h); b->out[2].patch[5] = 0x90;
    }

    b->pro_rt_half[0].name = "pro_rt_half1"; b->pro_rt_half[0].rva = PRO_RT_HALF_RVA; b->pro_rt_half[0].len = PRO_RT_HALF_LEN; b->pro_rt_half[0].ctx = PRO_RT_HALF_CTX;
    b->pro_rt_half[0].patch[0] = 0x31; b->pro_rt_half[0].patch[1] = 0xc9; b->pro_rt_half[0].patch[2] = 0x90;

    b->pro_rt_half[1].name = "pro_rt_half2"; b->pro_rt_half[1].rva = PRO_RT_HALF2_RVA; b->pro_rt_half[1].len = PRO_RT_HALF2_LEN; b->pro_rt_half[1].ctx = PRO_RT_HALF2_CTX;
    b->pro_rt_half[1].patch[0] = 0x45; b->pro_rt_half[1].patch[1] = 0x31; b->pro_rt_half[1].patch[2] = 0xff; b->pro_rt_half[1].patch[3] = 0x90;

    b->pro_rt_half[2].name = "pro_rt_half3"; b->pro_rt_half[2].rva = PRO_RT_HALF3_RVA; b->pro_rt_half[2].len = PRO_RT_HALF3_LEN; b->pro_rt_half[2].ctx = PRO_RT_HALF3_CTX;
    b->pro_rt_half[2].patch[0] = 0x31; b->pro_rt_half[2].patch[1] = 0xff; memset(b->pro_rt_half[2].patch + 2, 0x90, 4);

    b->pro_rt_half[3].name = "pro_rt_half4"; b->pro_rt_half[3].rva = PRO_RT_HALF4_RVA; b->pro_rt_half[3].len = PRO_RT_HALF4_LEN; b->pro_rt_half[3].ctx = PRO_RT_HALF4_CTX;
    b->pro_rt_half[3].patch[0] = 0x31; b->pro_rt_half[3].patch[1] = 0xff; memset(b->pro_rt_half[3].patch + 2, 0x90, 4);

    b->close_fix.name = "close_fix"; b->close_fix.rva = CLOSE_FIX_RVA; b->close_fix.len = CLOSE_FIX_LEN; b->close_fix.ctx = CLOSE_FIX_CTX;
    b->close_fix.patch[0] = 0x31; b->close_fix.patch[1] = 0xdb; b->close_fix.patch[2] = 0xe9;
    b->close_fix.patch[3] = 0x49; b->close_fix.patch[4] = 0x04; b->close_fix.patch[5] = 0x00; b->close_fix.patch[6] = 0x00;

    b->weather_fix.name = "weather_fix"; b->weather_fix.rva = WEATHER_FIX_RVA; b->weather_fix.len = WEATHER_FIX_LEN; b->weather_fix.ctx = WEATHER_FIX_CTX;
    b->weather_fix.patch[0] = 0x31; b->weather_fix.patch[1] = 0xc0; b->weather_fix.patch[2] = 0xc3;

    b->pro_taa2u.name = "pro_taa2u"; b->pro_taa2u.rva = PRO_TAA2U_RVA; b->pro_taa2u.len = PRO_TAA2U_LEN; b->pro_taa2u.ctx = PRO_TAA2U_CTX;
    memset(b->pro_taa2u.patch, 0x90, 3);

    b->low_shadows.name = "low_shadows"; b->low_shadows.rva = LOW_SHADOWS_RVA; b->low_shadows.len = LOW_SHADOWS_LEN; b->low_shadows.ctx = LOW_SHADOWS_CTX;
    b->low_shadows.patch[0] = 0xb8; put32le(b->low_shadows.patch + 1, 1u); b->low_shadows.patch[5] = 0x90;

    b->low_shadows2.name = "low_shadows2"; b->low_shadows2.rva = LOW_SHADOWS2_RVA; b->low_shadows2.len = LOW_SHADOWS2_LEN; b->low_shadows2.ctx = LOW_SHADOWS2_CTX;
    b->low_shadows2.patch[0] = 0x31; b->low_shadows2.patch[1] = 0xc0; memset(b->low_shadows2.patch + 2, 0x90, 4);

    b->rt_shadows[0].name = "rt_dyn_shadows"; b->rt_shadows[0].rva = RT_DYN_SHADOWS_RVA; b->rt_shadows[0].len = RT_SHADOWS_LEN; b->rt_shadows[0].ctx = RT_DYN_SHADOWS_CTX;
    b->rt_shadows[0].patch[0] = 0xb1; b->rt_shadows[0].patch[1] = 0x00; memset(b->rt_shadows[0].patch + 2, 0x90, 4);

    b->rt_shadows[1].name = "rt_lod_shadows"; b->rt_shadows[1].rva = RT_LOD_SHADOWS_RVA; b->rt_shadows[1].len = RT_SHADOWS_LEN; b->rt_shadows[1].ctx = RT_LOD_SHADOWS_CTX;
    b->rt_shadows[1].patch[0] = 0xb1; b->rt_shadows[1].patch[1] = 0x00; memset(b->rt_shadows[1].patch + 2, 0x90, 4);

    b->low_reflections.name = "low_reflections"; b->low_reflections.rva = LOW_REFLECTIONS_RVA; b->low_reflections.len = LOW_REFLECTIONS_LEN; b->low_reflections.ctx = LOW_REFLECTIONS_CTX;
    b->low_reflections.patch[0] = 0x39; b->low_reflections.patch[1] = 0xc0; memset(b->low_reflections.patch + 2, 0x90, 5);

    b->low_vol[0].name = "low_vol_raymarch"; b->low_vol[0].rva = LOW_VOL1_RVA; b->low_vol[0].len = LOW_VOL_LEN; b->low_vol[0].ctx = LOW_VOL1_CTX;
    b->low_vol[0].patch[0] = 0x31; b->low_vol[0].patch[1] = 0xc0; memset(b->low_vol[0].patch + 2, 0x90, 4);

    b->low_vol[1].name = "low_vol_lighting"; b->low_vol[1].rva = LOW_VOL2_RVA; b->low_vol[1].len = LOW_VOL_LEN; b->low_vol[1].ctx = LOW_VOL2_CTX;
    b->low_vol[1].patch[0] = 0x31; b->low_vol[1].patch[1] = 0xc0; memset(b->low_vol[1].patch + 2, 0x90, 4);

    b->lod_scale.name = "lod_scale"; b->lod_scale.rva = LOD_SCALE_RVA; b->lod_scale.len = LOD_SCALE_LEN; b->lod_scale.ctx = LOD_SCALE_CTX;
    if (g_lod_scale > 0) {
        static const uint8_t tail[11] = {
            0xc5,0xf9,0x6e,0xc0,
            0x89,0x05,0xb2,0x29,0x82,0x09,
            0x90
        };
        b->lod_scale.patch[0] = 0xb8;
        put32le(b->lod_scale.patch + 1, float_bits((float)g_lod_scale / 100.0f));
        memcpy(b->lod_scale.patch + 5, tail, sizeof(tail));
    }

    b->low_bvh.name = "low_bvh"; b->low_bvh.rva = LOW_BVH_RVA; b->low_bvh.len = LOW_BVH_LEN; b->low_bvh.ctx = LOW_BVH_CTX;
    b->low_bvh.patch[0] = 0x31; b->low_bvh.patch[1] = 0xc0; memset(b->low_bvh.patch + 2, 0x90, 4);

    b->motion_blur[0].name = "motion_blur1"; b->motion_blur[0].rva = MOTION_BLUR1_RVA; b->motion_blur[0].len = MOTION_BLUR_LEN; b->motion_blur[0].ctx = MOTION_BLUR1_CTX;
    b->motion_blur[0].patch[0] = 0x30; b->motion_blur[0].patch[1] = 0xc0; memset(b->motion_blur[0].patch + 2, 0x90, 4);

    b->motion_blur[1].name = "motion_blur2"; b->motion_blur[1].rva = MOTION_BLUR2_RVA; b->motion_blur[1].len = MOTION_BLUR_LEN; b->motion_blur[1].ctx = MOTION_BLUR2_CTX;
    b->motion_blur[1].patch[0] = 0x30; b->motion_blur[1].patch[1] = 0xc0; memset(b->motion_blur[1].patch + 2, 0x90, 4);
}

static int verify_main_pool(uint32_t pid, uint64_t base, const char *tag) {
    uint8_t q[8];
    unsigned i;
    (void)tag;
    for (i = 0; i < 10; i++) {
        uint64_t v;
        if (proc_read(pid, base + POOL_RVAS[i], q, 8)) return 0;
        memcpy(&v, q, 8);
        if (v != POOL_STOCK) return 0;
    }
    return 1;
}

static int write_main_pool(uint32_t pid, uint64_t base, uint64_t pool_new, const char *tag) {
    uint8_t q[8], cur[8];
    unsigned i;
    (void)tag;
    memcpy(q, &pool_new, 8);
    for (i = 0; i < 10; i++) {
        if (proc_write(pid, base + POOL_RVAS[i], q, 8) ||
            proc_read(pid, base + POOL_RVAS[i], cur, 8) || memcmp(cur, q, 8))
            return 0;
    }
    return 1;
}

static int apply_highres_heap(uint32_t pid, uint64_t base) {
    static const uint8_t heap_stock[9] = { 0x50,0x35,0x00,0x00, 0xbb,0x80,0x2d,0x00,0x00 };
    uint8_t cur[9], q[8], imm[4];
    uint64_t heap_now = 0, extra, pool_new;
    unsigned i;
    int relocate;

    if (!g_heap_pages) return 1;
    if (proc_read(pid, base + HEAP_SIZE_G_RVA, q, 8)) return 0;
    memcpy(&heap_now, q, 8);
    if (heap_now) return heap_now >= g_heap_pages;
    if (proc_read(pid, base + HEAP_PAGES_RVA, cur, 9) || memcmp(cur, heap_stock, 9)) return 0;
    if (!verify_main_pool(pid, base, "pro_highres")) return 0;

    relocate = g_heap_pages > HEAP_PAGES_ARRAY;
    if (relocate) {
        static const uint8_t lea1[7] = { 0x4c,0x8d,0x3d,0xcb,0x23,0x5c,0x0a };
        static const uint8_t lea2[7] = { 0x48,0x8d,0x0d,0x66,0x0e,0xea,0x05 };
        uint64_t h2 = 0;
        uint8_t *zero;
        int clean = 0;
        if (proc_read(pid, base + LEA1_RVA, cur, 7) || memcmp(cur, lea1, 7) ||
            proc_read(pid, base + LEA2_RVA, cur, 7) || memcmp(cur, lea2, 7) ||
            proc_read(pid, base + HEAP2_RVA, q, 8))
            return 0;
        memcpy(&h2, q, 8);
        if (h2 != HEAP2_STOCK) return 0;
        zero = malloc((size_t)g_heap_pages * 8u);
        if (zero && !proc_read(pid, base + NEW_ARRAY_RVA, zero, g_heap_pages * 8u)) {
            clean = 1;
            for (i = 0; i < g_heap_pages * 8u; i++)
                if (zero[i]) { clean = 0; break; }
        }
        free(zero);
        if (!clean) return 0;
    }

    extra = (uint64_t)(g_heap_pages - HEAP_PAGES_STOCK) * 0x10000u +
            (relocate ? HEAP2_ADD : 0u) +
            (g_fg_probe ? 0x02000000ull : 0ull);
    pool_new = POOL_STOCK - ((extra + 0x1fffffu) & ~(uint64_t)0x1fffffu);
    if (!write_main_pool(pid, base, pool_new, "pro_highres")) return 0;
    if (relocate) {
        static const uint32_t lea_rva[2] = { LEA1_RVA, LEA2_RVA };
        uint64_t h2 = HEAP2_STOCK + HEAP2_ADD;
        for (i = 0; i < 2; i++) {
            put32le(imm, (uint32_t)((int32_t)NEW_ARRAY_RVA - (int32_t)(lea_rva[i] + 7u)));
            if (proc_write(pid, base + lea_rva[i] + 3u, imm, 4) ||
                proc_read(pid, base + lea_rva[i] + 3u, cur, 4) || memcmp(cur, imm, 4))
                return 0;
        }
        memcpy(q, &h2, 8);
        if (proc_write(pid, base + HEAP2_RVA, q, 8) ||
            proc_read(pid, base + HEAP2_RVA, cur, 8) || memcmp(cur, q, 8))
            return 0;
    }
    put32le(imm, g_heap_pages);
    if (proc_write(pid, base + HEAP_PAGES_RVA, imm, 4) ||
        proc_read(pid, base + HEAP_PAGES_RVA, cur, 4) || memcmp(cur, imm, 4))
        return 0;
    return 1;
}

static int apply_base_highres_heap(uint32_t pid, uint64_t base) {
    static const uint8_t heap_stock[9] = { 0x50,0x35,0x00,0x00, 0xbb,0x80,0x2d,0x00,0x00 };
    uint8_t cur[9], q[8], imm[4];
    uint64_t heap_now = 0, h2 = 0, extra, pool_new;
    uint32_t target_pages = (g_res_pct > 75u) ? BASE_HEAP_PAGES_HI : BASE_HEAP_PAGES_MED;
    uint64_t heap2_add = (g_res_pct > 75u) ? BASE_HEAP2_ADD_HI : BASE_HEAP2_ADD_MED;

    if (!g_base_highres) return 1;
    if (proc_read(pid, base + HEAP_SIZE_G_RVA, q, 8)) return 0;
    memcpy(&heap_now, q, 8);
    if (heap_now) return heap_now >= target_pages;
    if (proc_read(pid, base + HEAP_PAGES_RVA, cur, 9) || memcmp(cur, heap_stock, 9)) return 0;
    if (proc_read(pid, base + BASE_HEAP2_RVA, q, 8)) return 0;
    memcpy(&h2, q, 8);
    if (h2 != BASE_HEAP2_STOCK || !verify_main_pool(pid, base, "base_highres")) return 0;

    extra = (uint64_t)(target_pages - BASE_HEAP_PAGES_STOCK) * 0x10000u + heap2_add +
            (g_fg_probe ? 0x02000000ull : 0ull);
    pool_new = POOL_STOCK - ((extra + 0x1fffffu) & ~(uint64_t)0x1fffffu);
    if (!write_main_pool(pid, base, pool_new, "base_highres")) return 0;
    h2 = BASE_HEAP2_STOCK + heap2_add;
    memcpy(q, &h2, 8);
    if (proc_write(pid, base + BASE_HEAP2_RVA, q, 8) ||
        proc_read(pid, base + BASE_HEAP2_RVA, cur, 8) || memcmp(cur, q, 8))
        return 0;
    put32le(imm, target_pages);
    if (proc_write(pid, base + BASE_HEAP_PAGES_RVA, imm, 4) ||
        proc_read(pid, base + BASE_HEAP_PAGES_RVA, cur, 4) || memcmp(cur, imm, 4))
        return 0;
    return 1;
}

static int patch_gtavi_session(uint32_t pid, const char *titleid, int already_open,
                               int *frozen, struct patch_bundle *b) {
    uint64_t base = 0;
    int already1 = 0, already2 = 0, already_ts = 0, already_ts2 = 0;
    int taa2u_applied = 0, taa2u_alr = 0;
    int hz_alr = 0, force120_hooked = 0, force120_alr = 0, hz_active = 0;
    int out_alr = 0, rt_half_alr = 0;
    int close_alr = 0, weather_alr = 0, pro_taa2u_alr = 0;
    int low_shad_alr = 0, low_shad2_alr = 0, rt_shad_alr = 0;
    int low_refl_alr = 0, low_vol_alr = 0, lod_alr = 0, low_bvh_alr = 0, mb_alr = 0;
    int fg_probe_hooked = 0, fg_probe_alr = 0;
    char flags[192];
    int match;

    match = verify_gtavi_process(pid, b->fps, &base);
    if (match == 0) {
        notify("%s eboot bytes do not match supported build. Nothing changed.", titleid);
        return EXIT_NO_TARGET;
    }
    if (match < 0 || !base) {
        notify("couldn't read %s memory. Nothing changed.", titleid);
        return EXIT_NO_TARGET;
    }

    if (g_heap_pages && !apply_highres_heap(pid, base)) {
        g_res_pct = 66u;
        g_pro_highres = 0u;
        build_patches(b);
    } else if (g_base_highres && !g_heap_pages) {
        apply_base_highres_heap(pid, base);
    } else if (g_fg_probe) {
        if (verify_main_pool(pid, base, "fg_rt"))
            write_main_pool(pid, base, POOL_STOCK - 0x02000000ull, "fg_rt");
    }

    if (g_output_res == 1440 || g_output_res == 1080)
        apply_site_group(pid, base, b->out, 3, "output_res", &out_alr);
    if (g_pro_taa2u)
        apply_optional_site(pid, base, &b->pro_taa2u, &pro_taa2u_alr);

    if (g_res_pct > 0) {
        int pssr_alr = 0;
        if (verify_site(pid, base, &b->taa2u) == 1 && !apply_site(pid, base, &b->taa2u, &taa2u_alr))
            taa2u_applied = 1;
        apply_optional_site(pid, base, &b->pssr, &pssr_alr);
    }

    if (g_pro_rt_half)
        apply_site_group(pid, base, b->pro_rt_half, 4, "pro_rt_half", &rt_half_alr);
    if (g_low_shadows >= 1)
        apply_optional_site(pid, base, &b->low_shadows, &low_shad_alr);
    if (g_low_shadows >= 2)
        apply_optional_site(pid, base, &b->low_shadows2, &low_shad2_alr);
    if (g_low_shadows >= 3)
        apply_site_group(pid, base, b->rt_shadows, 2, "rt_shadows", &rt_shad_alr);
    if (g_low_reflections)
        apply_optional_site(pid, base, &b->low_reflections, &low_refl_alr);
    if (g_low_volumetric)
        apply_site_group(pid, base, b->low_vol, 2, "low_volumetric", &low_vol_alr);
    if (g_lod_scale > 0)
        apply_optional_site(pid, base, &b->lod_scale, &lod_alr);
    if (g_low_bvh)
        apply_optional_site(pid, base, &b->low_bvh, &low_bvh_alr);
    if (!g_motion_blur)
        apply_site_group(pid, base, b->motion_blur, 2, "motion_blur", &mb_alr);

    if (apply_site(pid, base, &b->fps[0], &already1) ||
        apply_site(pid, base, &b->fps[1], &already2)) {
        notify("write failed. Restart GTAVI and check %s", LOG_PATH);
        return EXIT_WRITE_FAIL;
    }

    apply_optional_site(pid, base, &b->timestep, &already_ts);
    apply_optional_site(pid, base, &b->timestep2, &already_ts2);

    if (g_close_fix)
        apply_optional_site(pid, base, &b->close_fix, &close_alr);
    if (g_weather_fix)
        apply_optional_site(pid, base, &b->weather_fix, &weather_alr);

    if (g_refresh_hz != REFRESH_HZ_60) {
        uint8_t tmp[4];
        uint32_t prev_st = 0, cur_us = 0;
        if (!proc_read(pid, base + FORCE120_STATUS_RVA, tmp, 4))
            prev_st = (uint32_t)tmp[0] | ((uint32_t)tmp[1] << 8) |
                      ((uint32_t)tmp[2] << 16) | ((uint32_t)tmp[3] << 24);
        if (!proc_read(pid, base + G_TARGET_FRAMETIME_US_RVA, tmp, 4))
            cur_us = (uint32_t)tmp[0] | ((uint32_t)tmp[1] << 8) |
                     ((uint32_t)tmp[2] << 16) | ((uint32_t)tmp[3] << 24);
        if (prev_st == 1u) {
            hz_active = 1;
            force120_alr = 1;
            apply_site_group(pid, base, b->hz, 6, "refresh_hz_120", &hz_alr);
        } else if (prev_st == 2u) {
            force120_alr = 1;
        } else if (!(already_open && cur_us != 0)) {
            force120_hooked = install_force120hz(pid, base, frozen, &force120_alr);
        }
    }

    if (g_fg_probe)
        fg_probe_hooked = install_fg_runtime(pid, base, frozen, &fg_probe_alr);

    update_live_globals(pid, base);

#ifndef HOST_TEST
    if (*frozen) {
        kill((pid_t)pid, SIGCONT);
        *frozen = 0;
    }
#endif

    if (fg_probe_hooked)
        hook_fg_rt_upscalers(pid, base);

    if (force120_hooked) {
        uint32_t st = wait_force120hz_result(pid, base);
        if (st == 1u) {
            hz_active = 1;
            if (apply_site_group(pid, base, b->hz, 6, "refresh_hz_120", &hz_alr))
                trigger_fliprate_recalc(pid, base);
        }
    }

    format_opt_flags(flags, sizeof(flags), hz_active);
    if (already1 && already2 && (!g_res_pct || taa2u_alr))
        notify("already active (Res %u%%%s).", g_res_pct, flags);
    else if (taa2u_applied)
        notify("FPS Unlocked, Res %u%%%s", g_res_pct, flags);
    else
        notify("FPS Unlocked%s", flags);

    if (fg_probe_hooked)
        wait_and_dump_fg_runtime(pid, base);

    return EXIT_OK;
}

static int need_fast_poll(void) {
    return g_heap_pages != 0 || g_base_highres != 0;
}

static int need_early_freeze(void) {
    return need_fast_poll() || g_refresh_hz != REFRESH_HZ_60 || g_output_res != 0 ||
           g_pro_rt_half != 0 || g_pro_taa2u != 0 || g_low_shadows != 0 ||
           g_low_reflections != 0 || g_low_volumetric != 0 || g_lod_scale != 0 ||
           g_low_bvh != 0 || g_motion_blur == 0 || g_fg_probe != 0 || g_weather_fix != 0;
}

int main(void) {
    struct patch_bundle patches;
    struct eboot_proc procs[MAX_EBOOTS];
    uint32_t skipped[MAX_EBOOTS];
    unsigned skipped_n = 0, proc_n = 0, i;
    uint32_t patched_pid = 0;
    unsigned poll = 0, fails = 0;
    int first_session = 1, replaced = 0;
    char flags[192];

    clock_gettime(CLOCK_MONOTONIC, &g_t0);
#ifndef HOST_TEST
    syscall(SYS_thr_set_name, -1, PROC_NAME);
#endif

    if (lock_instance(&replaced)) {
        notify("already running, this copy exits");
        return EXIT_ALREADY_RUNNING;
    }
    log_open();
    load_settings();

    build_patches(&patches);
    format_opt_flags(flags, sizeof(flags), -1);
    notify("ready (Res %u%%%s%s).", g_res_pct, flags, g_daemon ? ", daemon" : "");

    for (poll = 0; g_daemon || elapsed_ms() < WAIT_TIMEOUT_MS; poll++) {
        uint32_t pid = 0;
        char titleid[16] = "?";

        if (list_eboot_procs(procs, &proc_n)) {
            if (!g_daemon && ++fails > LIST_TRIES) {
                notify("couldn't list running apps. Nothing changed.");
                return finish(EXIT_NO_PROC_LIST);
            }
            sleep(1);
            continue;
        }
        fails = 0;

        if (patched_pid) {
            int alive = 0;
            for (i = 0; i < proc_n; i++) {
                if (procs[i].pid == patched_pid) {
                    alive = 1;
                    break;
                }
            }
            if (alive) {
                uint64_t base = 0;
                if (!eboot_base(patched_pid, &base))
                    vip_session_tick(patched_pid, base);
                usleep(IDLE_POLL_USEC);
                continue;
            }
            patched_pid = 0;
            skipped_n = 0;
            poll = 0;
            g_vip_wx_last = 0u;
            g_vip_td_last = 0u;
            g_vip_last_tp = -1;
            g_vip_last_fp = -1;
            g_vip_fc_init = 0;
            g_vip_rc_play = 0;
        }

        for (i = 0; i < proc_n; i++) {
            if (is_skipped_pid(skipped, skipped_n, procs[i].pid))
                continue;
            if (!is_wanted_title(procs[i].titleid)) {
                add_skipped_pid(skipped, &skipped_n, procs[i].pid);
                continue;
            }
            pid = procs[i].pid;
            strcpy(titleid, procs[i].titleid);
            break;
        }

        if (pid) {
            int rc, freeze_req, frozen = 0;
            if (!first_session) {
                load_settings();
                build_patches(&patches);
            }
            freeze_req = need_early_freeze();
#ifndef HOST_TEST
            if (freeze_req && !kill((pid_t)pid, SIGSTOP))
                frozen = 1;
#else
            (void)freeze_req;
#endif
            rc = patch_gtavi_session(pid, titleid, first_session && poll == 0, &frozen, &patches);
#ifndef HOST_TEST
            if (frozen && kill((pid_t)pid, SIGCONT))
                logmsg("WARN", "SIGCONT to pid %u failed", pid);
#endif
            first_session = 0;
            if (!g_daemon)
                return finish(rc);
            patched_pid = pid;
            usleep(IDLE_POLL_USEC);
            continue;
        }

        usleep(need_fast_poll() ? FAST_POLL_USEC :
               (need_early_freeze() ? EARLY_POLL_USEC : POLL_USEC));
    }

    notify("GTAVI was not started within 10 min. Closed.");
    return finish(EXIT_NO_GAME);
}
