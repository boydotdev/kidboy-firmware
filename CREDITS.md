# Kidboy 0.1 credits

**Will and ChordBoy/Kidboy contributors** wrote the Kid firmware: the card state
machine, song library and player, drum mapping, speech store/decoder/uploader,
kid screens, session/backup adapters, pixel renderer, Todo Boy art/glyphs and
tests (much of it first written in the shared ChordBoy codebase before the
2026-10-17 split). GPL-3.0-only.

**Kid voices**: letter, number and cheer clips generated with
[ElevenLabs](https://elevenlabs.io) on Will's free-plan account for Will's
"learn with cars" game — non-commercial family use, with attribution
("voices elevenlabs.io" on the boot screen). The external bank contains
A–Z, 0–10 and cheer (38 clips), and the app carries 11–25 in the same voices; the demo WAV includes these voices and keeps
the same non-commercial/attribution terms. They are not GPL; see
[docs/PROVENANCE.md](docs/PROVENANCE.md). **Songs** are mostly public-domain melodies;
since task 2540 this private build also carries a few modern kids' songs
(Wheels on the Bus, I'm a Little Teapot, Baby Beluga, I Like to Move It and
others) for family use. Sources per song are in [docs/KID-MODE.md §4](docs/KID-MODE.md).

**Leo Kuroshita / [Hügelton Instruments](https://hugelton.com)**
([kurogedelic](https://github.com/kurogedelic)) created
[Felucca](https://github.com/hugelton/Felucca), our 1.6.1 platform: hardware,
audio, voices, effects, storage, USB/MIDI, loader and tools. Its PHASE waveforms
come from [CrispyZebra](https://github.com/hugelton/CrispyZebra); its DRUM voices,
Hügelton Sample Pack and FM6 factory patches remain in the shared engine data.
The MIT [Felucca-Engines](https://github.com/hugelton/Felucca-Engines) supplies
ANALOG, LOFI, TRIO, WHEEL, NOISE and shared DSP.

The following work remains in the image or its package:

- **Electrosmith and Emilie Gillet**: [DaisySP](https://github.com/electro-smith/DaisySP) physical models (MIT); **Emilie Gillet**: [Rings](https://github.com/pichenettes/eurorack) sympathetic strings (MIT).
- **Google Inc. and Pascal Gauthier**: msfa from [Dexed](https://github.com/asb2m10/dexed), FM6 synthesis (Apache-2.0).
- **Versilian Studios**: [VSCO-2 CE](https://github.com/sgossner/VSCO-2-CE) and [VCSL](https://github.com/sgossner/VCSL) instrument samples (CC0) — the PIANO, FLUTE and SAX sounds. Full source attribution is in `assets/samples-cc0/ATTRIBUTION.txt`.
- **The Inter Project Authors**: [Inter Tight](https://github.com/rsms/inter-tight), rasterized for the kid screens' text and giant letters/numbers and for platform safety screens (SIL OFL 1.1).
- **charlesvestal / [X0X](https://github.com/charlesvestal/fm1-x0x)**, **keremimo / [Melodee](https://github.com/keremimo/melodee)** and **zednaked / [Jangada](https://github.com/zednaked/jangada)**: second-core start/mailbox/guards, dual-core findings, FX split and hardening (GPL-3.0). Kidboy links the support but leaves the second core stopped. X0X also informed Felucca’s browser emulator design.
- **JieLi Technology**: three AC79 SDK package inputs, SPL/configuration/EQ (Apache-2.0).
- **Tony Gies / [klattsch](https://github.com/tgies/klattsch)**: VOICE design reference (MIT; no code copied), with formant data from Klatt (1980) and Hillenbrand et al. (1995).

Felucca contributions retained through the platform include ChanceTheMaker’s
TRS MIDI/bend/sustain/clock work, jasonpersinger’s ROOM-reverb fix and
second-core work credited to gospodindilly-ops. Original per-file notices remain
unchanged; this list does not replace them. Source-only upstream assets keep
their own notices, as explained in [LICENSING.md](LICENSING.md).

On the device the boot splash names the version, Felucca 1.6.1 and the voice
credit; there is deliberately no credits page a toddler could reach. Full
licence texts ship in [LICENSE](LICENSE) and [LICENSES/](LICENSES/).
