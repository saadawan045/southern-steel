# Timeline

Versions 1 to 4 were made on 28 December 2026, versions 5 and 5.1 on 29 December, version 5.2 on 30 December. Each is tagged, and `releases/` holds the plugin as it was. Between the tags, the commits are the actual edits in order, including the mistakes and their fixes.

## v5.2.0 - Dime's chain

![v5.2.0](docs/v5.2.0.png)

- The signal chain follows what Dime and his producer described: wah, Whammy, Furman EQ, MXR six band, noise gate, amp, flanger/doubler in the amp's loop, cabinet, then delay and reverb. Before this the gate came after the amp.
- Reinventing the Steel: the MXR flanger/doubler is on, as the producer listed it.
- The Great Southern Trendkill: chorus and flanged amp are off, since Dime only used them now and then.
- New Found Power: voiced as the Warhead, which he plugged straight into, so both outboard EQs are off.
- The Doubler now comes before delay and reverb, because it stands in for a second recorded take.
- Album curves and loudness refitted. Fixed a small bump after moving a unit while a note rings.

Sources: Guitar World's [Far Beyond Driven](https://www.guitarworld.com/features/dimebag-darrell-far-beyond-driven), [Trendkill](https://www.guitarworld.com/gw-archive/archive-dimebag-darrell-discusses-panteras-1996-album-great-southern-trendkill), [Reinventing the Steel](https://www.guitarworld.com/features/producer-sterling-winfield-on-the-making-of-panteras-final-album-reinventing-the-steel) and [signature gear](https://www.guitarworld.com/features/dimebag-darrell-reinventing-squeal) articles, the Vulgar-era quote on [Equipboard](https://equipboard.com/pros/dimebag-darrell), and [Ultimate Guitar](https://www.ultimate-guitar.com/articles/features/complete_guide_to_pantera_cowboys_from_hell-47369). No rig is documented for the 1983-88 albums or Rebel Meets Rebel; they use the same order.

Saved projects keep their old order until you pick the album again.

## v5.1.0 - A gate that learns

![v5.1.0](docs/v5.1.0.png)

- The noise gate finds its own threshold. When you stop playing it measures how noisy the guitar is and sits just above that; the Threshold knob is now the lowest it will go. Turn the Hum Filter off for a fully manual gate.
- It listens below 1800 Hz, so sharp mains buzz no longer looks like playing. On a real recording of a buzzing guitar, v5.0.0 let the noise through all the time; now none gets through, on any album.
- It remembers the noisier level when you touch the strings, so letting go does not open it.
- The gate panel shows the level it has learned.
- New test (`--stage buzz`), and the long-session speed test now compares like with like.

## v5.0.0 - Squeals and songs

![v5.0.0](docs/v5.0.0.png)

- Pinch harmonics get through: about 22 dB more gain range, no more stacked cuts at 650-800 Hz, and a Squeal knob that lifts pinch harmonics only. Tuned on a real recording of pinch harmonics.
- The pedalboard shows its direction: guitar in on the left, speakers out on the right, numbered slots, arrows, and what "before" and "after" the amp mean.
- Matching works from an ordinary stereo song. It listens to the sides of the mix, where double-tracked guitars sit. Matches are remembered per album.
- Album targets eased: the earlier ones were too scooped. They are still estimates until a song is loaded.
- 16x oversampling, needed for the extra gain. Fixed a settling thump that the Doubler could replay after a switch.

Projects saved with v4 keep their old knob positions but will be louder and more distorted. Pick the album again to get the new tone.

## v4.0.0 - Stage ready

![v4.0.0](docs/v4.0.0.png)

- Self-learning hum filter in the noise gate, with an optional squeal catcher.
- Fault recovery: a unit that fails is restarted on its own, and rested if it keeps failing.
- Stress-test suite: hum, faults, sample rates, long sessions and live abuse.
- Fixed: processing spikes at small buffers, and a click when moving units mid-note.

## v3.0.0 - Rehearsal room

![v3.0.0](docs/v3.0.0.png)

- Interface redrawn as a real rig: pedalboard, handwritten setlist, needle meters, worn hardware.
- Fixed before release: the first draft of this design could hang the host while the plugin unloaded.

## v2.0.0 - Movable chain

![v2.0.0](docs/v2.0.0.png)

- Fourteen units that can be dragged into any order.
- New pitch, wah, overdrive, delay and reverb. Flanger and chorus became units of their own.
- Record matching.
- Each album shaped after the amp, with its own cabinet, so they sound less alike.
- Fixed: a flickering fade that added a faint tone near 22 kHz.

Projects saved with v1 sound different from here on.

## v1.1.0 - Tuned on real playing

Interface unchanged from v1.0.0.

- Brighter and less boomy, after testing with real dry guitar takes instead of a synthetic one.
- Loudness matched between albums. One check fails by design: loudness on the synthetic guitar, which no longer sets the levels.
- Mark on the input meter at -8 dB.

## v1.0.0 - First version

![v1.0.0](docs/v1.0.0.png)

- Eleven album tones, gate, two EQs, amp, cabinet, doubler and cabinet IR loading.
