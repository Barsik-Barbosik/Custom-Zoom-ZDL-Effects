# ZoomTris

<img src="../../docs/images/zoomtris.png" width="538" height="358" alt="ZoomTris screen image">

A falling-block game on the pedal's screen, played with the guitar. Move
and turn four-cell pieces as they fall into the well; a full row clears.
Uses the [gamepad](../common/gamepad/README.md) library.

Status: version 1.12; works on a B1Xon; also plays in an
emulator running the MS-70CDR 2.10 firmware (untested on other real pedals). SFX, effect id 540.

## How to play

1. Put ZoomTris first in a patch (it listens to what comes before it). With
   Input on Mute you hear only the game sounds; with Input on Play the sounds are added
   to the guitar. Turn the effect off to hear the guitar alone.
2. Default controls:
   - **Left** = low E string open (E2): moves the piece left.
   - **Right** = low E string, 3rd fret (G2): moves it right.
   - **Down** = A string open (A2): while held, the piece falls a row every
     3 frames, about 10 rows a second (1 point a row). A new piece waits until
     Down is let go.
   - **Turn** = high e string open (E4): turns the piece clockwise, starts a
     game and restarts after GAME OVER. One turn per note: pick the note
     again (or let it stop for ~0.13 s) for the next turn.
   With **Ctrl** on Pedal the pedal's own arrow buttons play instead of the guitar
   (LEFT, RIGHT, DOWN as above, UP = turn / start); the pitch tracker is off and
   the OS ignores those buttons while the game is on screen. HOME and MENU still
   leave. Works on a B1Xon; the same switch is built in for the MS-70CDR, MS-50G
   and MS-60B. In an emulated MS-70CDR (stock 2.10) UP, DOWN and LEFT play (RIGHT not tried) and pressing
   knob 1 (MENU) leaves; **untested on a real MS pedal**, and on the MS-50G and
   MS-60B not even in the emulator.
3. Holding the Left or Right note repeats the move (after 0.3 s, 5 moves a
   second). Mute the strings between notes; playing the same note again is a
   new press.
4. The well is dark, 10 cells wide and 16 high (cells 5 x 4 pixels with a
   1-pixel gap, so they look square on the screen), between grey walls.
   Landed cells are light outlines, the falling piece is solid. Four framed
   boxes on striped backgrounds: SCORE and LINES on the left, NEXT (the
   next piece) and LEVEL on the right. Every 10 cleared rows the level
   rises and the pieces fall faster. Clearing more rows at once scores
   more.
5. Little animations: cleared rows wipe away from the centre, a landed
   piece blinks once, and at GAME OVER the well fills from the bottom, then
   GAME OVER shows in big letters with the note that starts a new game.
6. The title screen shows the note that starts a game ("PLAY E4 / TO START").
7. Sounds: a click for a move, a blip for a turn, a thud when a piece lands,
   rising notes for cleared rows (a longer run for 4 rows or a new level) and
   a long falling tone at GAME OVER. The game doesn't hear its own sounds.
8. Music while a game runs: the traditional folk song Korobeiniki (a pulse-wave
   melody) over a triangle bass, with a bass fill halfway, and a simple
   chiptune drum track (kick, hat, snare, hat, one at a time, like the NES
   channels). The Level knob sets the volume of all of it.

The game runs only while its picture is on screen, so it pauses on the
knob pages.

## Knobs

| Knob | Values | Does |
|---|---|---|
| Ctrl | Notes, Pedal | Notes (default): the guitar plays. Pedal: the pedal's arrow buttons play and the guitar is not listened to (MS pedals: emulator only, see above). |
| Left, Right, Down, Turn | E1..G6, "--" | Each button's note. Turn the knob to pick a note, or turn it and then play the note (within ~4 s, held ~0.3 s): the game learns it and the knob jumps to it. |
| Level | Off, 1..10 | Volume of the game sounds, the tune, the bass and the drums |
| Input | Play, Mute | Mute (default): the guitar is muted, only the game sounds and the music play. Play: they are added to the guitar. |

## Build

```
python -B src/zoomtris/build.py --out P          # P = a scratch path
python -B src/zoomtris/build.py --nop --out P    # knobs and cover only, NOP audio
```
