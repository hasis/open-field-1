# fx train

Up to four effects in a row on every synth and drum sound, and on every tape track. On a sound it's one more effect in the sound's own list, called **train**. The train has four wagons, one for each knob colour. Each wagon carries an effect, and the coupled ones play in order after the engine (on a tape track, after the track).

## Turning it on

- **Shift + T3** opens the sound's list of effects, as always. **train** is in it by name, among the unit's own effects and the ones other packs add (on my unit, just under terminal). Pick it.
- The effect the sound had goes onto the wagon under the lamp: the blue one, unless you've moved the lamp with a tap.
- **T3** now shows the train: the four wagons. From any other page of the sound, T3 brings you back to it.
- On a sound that isn't on train, T3 is the stock effect page. Nothing changes there.
- Pick any other effect in the list and the sound goes back to one effect, and stays that way after a restart. Its wagons are kept: pick train again and they come back as you left them, with the effect you'd just picked on the wagon under the lamp.

It works the same on drum sounds.

The master isn't there yet. **train** shows in the master effect's list on the mixer too, but picking it there does nothing: the master keeps its own effect. The train on the master comes in a later version.

## On the train

- **T3**: the effect page of the wagon under the lamp, with all its knobs. T3 there brings you back to the train.
- **Hold T3** (about half a second): your saved trains (below).
- **Shift + T3**: the list of effects, as on any sound.
- T1, T2 and T4 leave the page.

The knobs:

- **Turn**: choose the wagon's effect. The sound follows a moment after you stop turning.
- **Tap**: open that wagon's effect page, with all its knobs. The lamp moves to that wagon, and T3 brings you back. On an empty wagon nothing happens. On a wagon carrying another pack's effect, its values page opens (below).
- **Hold**: uncouple the wagon (it goes quiet and costs nothing) or couple it back.
- **Shift + turn**: move the wagon one step along the train.
- **Shift + tap**: random settings for that effect.
- **Shift + hold**: back to its starting settings.

## A pack's effect's values

Tap a wagon that carries another pack's effect and its values page opens over the train: the effect's name, and for each knob its value in that knob's colour over the value's name, as the effect counts it (`off` while the wagon is uncoupled).

- **Turn** a knob: that value, a 64th of its range a step.
- **Tap** any knob, or **T3**: back to the train.
- **Shift + tap**: random values.
- T1, T2 and T4 leave the page.

The values stay the wagon's: the sound, its file, your saved trains and the LFOs see them as before.

## On the tape tracks

Each tape track has a train of its own: tracks 1 to 4, and 5 to 8 with 8 tracks.

- **On the mixer, shift + the Nth knob's click** opens track N's train. With the mixer key held (8 tracks' page of tracks 5 to 8), it's track N + 4.
- It's the same train page and the same knobs: turn, tap, hold, shift + turn, shift + tap, shift + hold, as above. There is no lamp: a track has no effect of its own.
- **Tap** a wagon: its values page, each value as a per cent of its knob. Turn to change, tap or the mixer key to go back, shift + tap for random values.
- **T1 to T4**: track 1 to 4's train, in the half you're on (1-4 or 5-8). The key of the track you're on takes you to its partner in the other half: T1 on track 1 is track 5, and T1 again is track 1.
- **The mixer key**: from the values page back to the train, from the train out.
- Opened with keys held (TAPE and the mixer key for tracks 5 to 8), letting go of them can change the mode. The train then shows again in the new mode, once, as long as you haven't touched any of its keys yet.

The effects on a track: delay, fazer, grid, mother, phone and punch, the ones that have run on a track. Other packs' effects don't ride on a track: the base gives a pack eight places to run them, and the sounds' trains use all eight.

All the tracks' trains share one budget, apart from the sounds': 200,000 cycles a block. Turning onto an effect that won't fit skips it; if nothing fits, FULL.

The trains are kept with the tape, in its own file: a copy of the tape copies them, and the tapes you saved with tape train or snowtrain keep their trains.

With 8 tracks, the tracks' trains need an 8 tracks that hands them its tracks (one that calls `op1f_tapetrain_block`). 8 tracks 11 doesn't: then the tracks' trains aren't offered, shift + click on the mixer stays the unit's, and the log says why. Without 8 tracks they always work.

## Which effects

All the unit's own effects except the vocoder (fazer only if you've unlocked it), plus the effects other packs add. The same effect can sit on two wagons. On the wagon under the lamp, other packs' effects are skipped: they can sit on the other three.

The train has a processing budget. Turning onto an effect that won't fit skips it and lands on the next one that does. If nothing fits, the screen shows FULL in red for a second.

If a wagon carries another pack's effect and you remove that pack, the wagon stays, silent and drawn empty, with its settings kept. Put the pack back and it plays again.

## Saved trains

**Hold T3** on the train for the list of saved trains.

On the list:

- **Blue**: scroll. Tap blue or press T3 to load.
- **Tap ochre**: rename. Blue moves along, ochre changes the letter, grey or T3 keeps it, red cancels.
- **Tap grey**: save the train you're on. A new save takes the first free slot, named "chain" and its number.
- **Hold red**: delete.

Saved trains are files, 64 slots, in the `fx` folder in disk mode. Copy them to your computer or swap them with friends.

## Your sounds

- Each sound keeps its own train, on every synth and drum slot.
- Save a sound that's on train and the train goes into the sound file with it, and comes back when you load that sound.
- Sounds you set up with an older fx train, with two or more wagons coupled, come back on train by themselves a moment after they load, everything as you saved it. A sound with one wagon loads as that plain effect.

## With lfo

- T4 from the train shows the sound's LFO page. With lfo 12 or later, that's the UFOs when the sound is on ufo, and T3 from the UFOs brings you back to the train. See lfo's manual.
- On the stock LFO page, the FX destination knob steps through the train's wagons only on a sound that's on train. On any other sound it's stock.

## Without the pack, or on an older open-field

A sound that was on train plays the effect that was under the lamp, as it was saved. Your saved trains stay on the disk.

fx train 18 needs open-field 0.17 or later. Older releases leave it out (the start screen counts it as left out), and nothing of it runs. The install page puts on 0.19, and the start screen then shows `1.7.3 - open-field 0.19`.

## Version 19

Version 19 adds the tape tracks' trains and the values page of a pack's effect. It has been built and tested on a computer only, not yet on a unit.

## Version 18

Version 18 has run on a unit, beside lfo 12, and I've played it: old trains on a synth sound and a drum sound coming back on train by themselves, most of the keys above, saving a train, the list of effects, another effect and back, a restart, and train picked on the master.

Not tried on a unit yet: a sound saved and loaded again, on train and off it; loading a saved train from the list; moving a wagon (shift + turn); holding a knob to couple or uncouple it, shift + hold and shift + tap; renaming and deleting on the list of saved trains; a wagon carrying another pack's effect; MIDI changing the effect of a sound that's on train; the LFO page's FX destination on a sound that's on train; and turning onto an effect that won't fit (the budget skip, new in version 17).

To go back, copy fx train 16 over it, the last version before 18 that has run on a unit (17 never has): [its file is at commit `2bcfe6a`](https://github.com/LaP0573/open-field-packs/raw/2bcfe6a7c946357002db0bbee3d2714466b458c3/fx%20train.pack). Version 16 reads 18's sounds and saved trains as its own, and a sound you took off the train plays all its coupled wagons again there. T3 is then the train's on every sound, as it was.

One known case, rare but real. On the wagon under the lamp:

1. Turn it to none and press another sound's key within about 0.15 s, before the turn has taken.
2. Later, turn the same wagon to an effect and again press another sound's key that quickly.

The train can then play a different effect than it shows, and go over its budget. To fix it, turn that wagon to an effect that fits, or hold it to uncouple it.
