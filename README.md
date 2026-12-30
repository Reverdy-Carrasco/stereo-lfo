# stereo lfo

An [open-field](https://github.com/LaP0573/open-field) pack for the OP-1 Field (OS 1.7.3). It adds panning to two of the unit's own LFOs, TREMOLO and VALUE, on their own pages. Nothing is added to the list of LFOs.

| TREMOLO, on the pan | VALUE, on the pan |
|---|---|
| ![TREMOLO's page: the lower destination is two loudspeakers back to back](docs/images/tremolo-pan.png) | ![VALUE's page: DEST is the note and loudspeaker, PARAMETER is PAN](docs/images/value-pan.png) |

*Captured in the op1emu emulator.*

On the stock unit, ELEMENT, RANDOM, MIDI and VELOCITY can already move the pan. TREMOLO and VALUE, the two that swing back and forth, cannot.

## Use

| LFO | Do this | Result |
|---|---|---|
| TREMOLO | Click the red knob | The lower amount moves the pan instead of the volume. Click again to go back |
| VALUE | Turn DEST (grey) past FX FREE | The note and loudspeaker, then the same with FREE |
| VALUE | Turn PARAMETER (red) | VOLUME, PITCH or PAN |

- It works on synth and drum sounds.
- On a synth, each note moves on its own. With FREE, all notes move together.
- The settings are saved with the sound.
- Without the pack, TREMOLO goes back to the volume and VALUE to FX FREE.

## Good to know

- **Some effects turn the sound back to mono.** If you hear no movement, switch the effect off with T3.
- **The LFO starts again with each note.** On short drum hits, use a fast speed, or VALUE with FREE.
- **DBOX moves as a whole**, not hit by hit, and after its effect.
- **Another pack's picture of VALUE's page**, as fx train's: the new destination is painted over it. If that picture is laid out differently, DEST stops at FX FREE.

## Install

The pack was built and tested with open-field's base 89 (`base.pack`).

1. Copy [`out/stereo lfo.pack`](out/stereo%20lfo.pack) into `packs/`, in disk mode.
2. Restart the unit.

If the unit does not start, hold `Help` at boot to disable all packs, then delete the file.

## State

**Version 3, 30 December 2026. Validated on an OP-1 Field** with eg and fx train. It keeps VALUE's new destination apart from eg's settings and shows it over fx train's page. Sounds saved with version 1 are brought over. In op1emu, both orders with eg hold after a restart. Version 2 was not published.

Version 1, 29 December 2026, was validated on an OP-1 Field too, after tests in the [op1emu](https://github.com/atticusmas/op1emu) emulator:

- TREMOLO and VALUE on a synth, a sampled drum kit and DBOX; TREMOLO on AMP with a line input.
- TREMOLO left on the volume plays the same as stock, sample for sample.
- VALUE's settings are still there after a restart.
- Six held notes at the unit's timing play without a break.
- Runs next to 8 tracks, lfo, sidechain, maestro, tape recall, eg, scribble, lfo presets and amp fx, all loaded together. Tested apart with fx train.

Not tested: a preset of [lfo presets](https://github.com/Reverdy-Carrasco/lfo-presets) saved and loaded with these settings.

## How it works

The pack changes six words, all in the LFOs' tables of functions, and no code of the firmware.

| Address | Sum | What stands there |
|---|---|---|
| `0x840ade00` | `0x6f2d8fbb` | TREMOLO's apply |
| `0x840ae38c`, `0x840ae3a8`, `0x840ae3c4` | `0x318f26d0` | VALUE's apply: synth voice, drum voice, effect |
| `0x840ae394`, `0x840ae3b0` | `0x9deabfb6` | VALUE's answer for a note's level |

- **TREMOLO.** The firmware's function multiplies a voice's volume, 128 words, by its wave. The pack hands it 128 words that say "the middle" instead. What comes back is the voice's place between left and right.
- **VALUE.** The firmware's own oscillator (`0x8d50d3fa`) moves the voice's volume, pitch or pan.
- **The pan.** The firmware already keeps 128 words of pan for each synth voice (`0x11903e04`) and reads them in its mix. The drum sampler takes the pan with the key's settings. DBOX has no pan of its own, so a sound stage balances the whole drum. On AMP, the input is balanced before the amp.
- **What is saved.** TREMOLO's choice is in the sixth of the LFO's eight words, which it does not use. VALUE's is in the DEST word, in twelve values just under its end that the firmware reads as FX FREE. Version 1 used VALUE's seventh word, where eg keeps its sustain and release; its sounds are brought over when they load.
- **The pages.** They are made on the unit from its own `duallfo.svg`, `singlelfo.svg` and `reroutelfo.svg`. The pack carries the instructions only.

**The pack calls the firmware from the audio thread, which open-field's guide advises against.** The functions are the two LFOs' own, which the firmware runs on that thread itself, and the one that turns cents into pitch (`0x8d504574`), which it also calls there.

## Build

In an open-field checkout with the open-xy toolchain, copy `examples/stereo-lfo/` into its `examples/`. `DISPLAY_FOLDER` is `content/display` from your own unit.

```bash
python3 -I tools/table_build.py --profile examples/stereo-lfo/profile.json --all
python3 -I tools/pack_build.py pictures \
    --recipe examples/stereo-lfo/recipe.json \
    --out examples/stereo-lfo/stereo_lfo_pictures.s
python3 -I tools/pack_build.py card --display DISPLAY_FOLDER \
    --recipe examples/stereo-lfo/recipe.json \
    --out examples/stereo-lfo/stereo_lfo_card.s
python3 -I tools/pack_build.py build3 \
    --recipe examples/stereo-lfo/recipe.json \
    --profile examples/stereo-lfo/profile.json \
    --out "out/stereo lfo.pack"
```

Built with open-field commit `f30430a` and open-xy commit `f10f6bd`.

No firmware binary is in this repository.

## License

MIT, see [LICENSE](LICENSE). By Reverdy-Carrasco, on top of [open-field](https://github.com/LaP0573/open-field).
