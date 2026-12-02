# Acoustic Orbitarium — Sound in Space

![Generated spatial audio observatory concept](/images/showcase/graphics-acoustic-orbitarium/tile.svg)

*Original concept illustration; not a native screenshot.*

## An immersive acoustics expedition

Navigate a glowing orbital listening chamber. The virtual listener sits at the origin while a real OpenAL source travels around an adjustable orbit. Change the radius and azimuth to explore positional cues. Opening a physical device requires clicking **OPEN DEVICE / PLAY SPATIAL SOUND**: no output device opens by default.

## Mathematical foundations

A circular source trajectory with radial distance \(r\) and azimuth \(\theta\) is

$$\mathbf p=(r\cos\theta,0,r\sin\theta),\qquad x[n]=A\sin(2\pi f n/f_s).$$

Real PCM samples are uploaded through the installed OpenAL `alBufferData`; native `alSource3f` moves the actual audio source relative to the listener. The orbit lines are explanatory visualization, not psychoacoustic measurements.

## Pipeline

```mermaid

flowchart LR

   P[Frequency and orbital coordinates] --> S[OpenAL PCM source]

   S --> O[Optional playback device]

   P --> V[SDL2 ImGui orbit room]

   A[OpenAL device-free enum] --> T[Headless CTest]

```

## Acceptance and safety

`--verify` checks the actual installed OpenAL API without opening a sound device. GUI audio is opt-in; the RAII audio scene releases device, context, source and buffer on stop or application exit. F1 shows About; F11 toggles fullscreen using the shared application adapter.

## Desktop concept

![Generated audio UI concept](/images/manuals/graphics-acoustic-orbitarium/concept/window.svg)

*Concept, not a screenshot. Replace only after a native application capture.*

The original build played audio successfully on the development host using DirectSound and WinMM. WASAPI exposed a wave-format ABI mismatch. The revised package and this updated diagnostic path require native verification.

The device selector lists playback endpoints for the selected OpenAL backend. `--verify-audio` explicitly opens the default endpoint, starts a 220 Hz tone, and checks its playback state. It writes `acoustic-orbitarium-diagnostic.log` in the working directory. This is separate from the device-free CTest. Backend selection uses `ALSOFT_DRIVERS` before process startup; the GUI displays the requested backend rather than claiming that it can switch an initialized OpenAL library.