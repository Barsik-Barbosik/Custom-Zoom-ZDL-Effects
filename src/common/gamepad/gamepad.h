/* gamepad: the guitar as a game controller, and a live game screen.
 *
 *   gp_pitch.h   pitch tracker: the note played, and whether one is
 *   gp_map.h     bindings note -> button (LEFT, RIGHT, A, B), learning a note
 *   gp_keys.h    the pedal's own buttons (arrows, ENTER ..) as game buttons
 *   gp_screen.h  the frame shown on the effect's screen (~30 frames/s)
 *   gp_draw.h    fills, boxes, a 3x5 font, numbers
 *
 * Include zmenu.h first (stream mode: ZM_STREAM 1, ZM_DESC, ZM_MAGIC,
 * ZM_FLOPPY_FXID): gp_screen uses its firmware table (zm_fws, zm_fw_ok,
 * zm_visible, zm_in_ram) and the effect writes its knobs with zm_set_col.
 *
 * Rules (as every library in src/common): force-inlined helpers, no globals,
 * no stack arrays, no integer or float divide, no libm. See README.md. */
#ifndef GAMEPAD_H
#define GAMEPAD_H
#include <stdint.h>

#ifndef ZMENU_H
#error "include zmenu.h (stream mode) before gamepad.h"
#endif

#define GP_DO_PRAGMA(x) _Pragma(#x)
#define GP_EXPAND_PRAGMA(x) GP_DO_PRAGMA(x)
#define GP_INLINE(f) GP_EXPAND_PRAGMA(FUNC_ALWAYS_INLINE(f))

#include "gp_pitch.h"
#include "gp_map.h"
#include "gp_keys.h"
#include "gp_screen.h"
#include "gp_draw.h"

#endif /* GAMEPAD_H */
