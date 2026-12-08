# fxinfo: what an effect offers to the chain

fxinfo lets a ZDL effect tell the other effects in the same patch chain
what it offers. A sound source, for example, can publish the names of its
sounds, so a sequencer can show them without keeping its own copy. The
reader does not need to know the writer's effect id.

fxinfo is separate from [midibus](../midibus/README.md). An effect can
publish info without using MIDI, and use MIDI without publishing info. The
two only share the memory layout: the info block lies just below the place
of midibus' port block.

This page is the contract: the block layout and the rules below.
`fxinfo.h` in this folder is one implementation in C (MIT).

## Status

| | |
|---|---|
| Version | 1 |
| Tested | B1Xon 1.30 (G1on family): SndBank's list shown by MelodyBox, delete / move of SndBank |
| Used by | SndBank (publishes its sounds and channels) and MelodyBox (shows the sound names; sends a track over midibus only while a live block says its channel is played, else plays it itself), both in development |

## Where the block is

Every chain slot has a memory area. `ctx[3]` points at the own slot's
descriptor (base, end, length); slot s's descriptor = own `ctx[3]` +
12 × (s − own slot). See [midibus](../midibus/README.md#how-an-effect-finds-the-other-slots)
for the details and the checks.

With `end` rounded down to 8:

| Bytes | What |
|---|---|
| `end - 128` .. `end` | midibus' port place (used or not) |
| `end - 144` .. `end - 128` | info header (16 bytes) |
| below the header | the record (its length in the header) |

The header and the record together take what the publisher reserves (its own
choice, 256 bytes unless its record is longer). A publishing effect keeps the
last 128 bytes (the MIDI port place) plus that reservation of its area free.
A record is at most 1008 bytes; readers accept any length up to that, whatever
they reserve for themselves.

## Header

All words are 32-bit little-endian.

| Offset | Field | Meaning |
|---|---|---|
| +0 | magic | 0x4F464E49 ("INFO" in memory), written last |
| +4 | meta | bits 0-7 version (1), bits 8-15 own slot number, bits 16-31 record length in bytes (a multiple of 4, at most 1008) |
| +8 | sum | meta + all record words (wrapping 32-bit sum) |
| +12 | heartbeat | +1 at every publish |

## Record

Items one after another. Each item is a word, type (bits 0-7) | count
(bits 8-15) | width (bits 16-23), followed by count entries of width bytes,
padded to 4 bytes at the item's end. Readers skip types they don't know.

| Type | Name | Entries |
|---|---|---|
| 0 | end | ends the record early |
| 1 | sounds | width 4, one per sound in program order (sound 0, 1, ..): byte 0 kind (0 melodic, 1 drum kit), bytes 1-3 the name (ASCII 0x20-0x7E, NUL padded) |
| 2 | channels | count 1, width 4: bit c = MIDI channel c + 1 is played. A block without it plays no channel |

Planned: the names of a drum kit's notes (a sequencer shows them instead of
note names).

In development (data: published by Floppy and SndBank; user: by SongBox
and MelodyBox; read by SongBox and MelodyBox to find their storage):

| Type | Name | Entries |
|---|---|---|
| 4 | data | width 4, one per storage knob other effects may write: byte 0 knob (1-9), byte 1 the patch field's bits, byte 2 low bits the publisher keeps (its own settings; others leave them as read), byte 3 flags (0). Short form (SndBank2, whose record has no room for 9 entries): count 0, the item word only = the nine knobs at the Floppy widths 13 13 13 8 8 8 8 27 8 |
| 5 | (retired) | was: the sender slot a sound source plays. A sound source now plays every sender; senders keep to their own MIDI channels (midibus README) |
| 6 | user | count 0 (the item word only): the publisher stores its data in the storage after it. A storage user uses every block with a data item in its owner range: the slots after it up to the next slot whose live block has a user item, wrapping from the last slot to slot 1 |

## Writer rules

1. Publish at least every 128 audio calls: write the whole block when it is
   not this record (fresh area, moved, overwritten: magic 0, record, meta,
   sum, magic last), else only count the heartbeat.
2. Stop when the own slot is being replaced (the own record no longer the
   own effect's): the area then belongs to the next effect.

## Reader rules

1. Look at least 256 audio calls apart (so a live writer has published in
   between). Skip the own slot.
2. A block counts when its magic, version, slot field (= the slot it was
   found in), length and sum are right **and** its heartbeat moved since
   the previous look. Blocks of removed effects stay in memory with a
   frozen heartbeat.
3. Copy what you need into your own state. The other area may change at
   any time.

## C library

```c
#include "fxinfo.h"

/* writer: a static const record */
static const uint32_t info[] = {
    FI_ITEM(FI_SOUNDS, 2u, 4u),
    FI_ENTRY4(FI_K_MELODIC, 'P', 'B', 0), FI_ENTRY4(FI_K_MELODIC, 'E', 'P', 0),
    FI_ITEM(FI_CHANNELS, 1u, 4u), 0x3u,
};
fi_publish(ctx, info, 5u);                     /* every <= 128 calls */

/* reader: every >= 256 calls, per other slot s */
a = fi_at_slot((uint32_t)ctx[3], own, s);      /* header address or 0 */
if (a && ((const volatile FiHdr *)a)->hb != last_hb[s])
    p = fi_item(a, FI_SOUNDS);                 /* item word address or 0 */
```

The functions are force-inlined, use no stack arrays, divides or globals
(the ZDL code rules). Call the reader from cold code (`.text`): it is a few
hundred bytes.

Size option: an effect that has already checked its area at the entry can
define `FI_OWN_HDR(d)` before the include (the own header from the area
descriptor at `d`, for example `((*(const volatile uint32_t *)((d) + 4) &
~7u) - FI_TOP - FI_HDR)`); `fi_publish` then skips `fi_hdr_at`'s checks
(SndBank -128 B).
