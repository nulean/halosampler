<p align="center">
  <img src="docs/banner.png" width="560" alt="halosampler">
</p>

<p align="center">
  a soft little sampler for fl studio<br>
  paste a link, chop it, drag it in
</p>

<p align="center">
  <a href="https://github.com/nulean/halosampler/raw/main/release/halosampler-windows.zip">download</a>
  &nbsp;·&nbsp;
  <a href="#install">install</a>
  &nbsp;·&nbsp;
  <a href="#building">build it yourself</a>
  &nbsp;·&nbsp;
  <a href="https://soundcloud.com/nulea">made by nulea</a>
</p>

<br>

<p align="center">
  <img src="docs/main.png" width="32%" alt="main view">
  <img src="docs/video.png" width="32%" alt="type beat video">
  <img src="docs/bpm.png" width="32%" alt="bpm and key">
</p>

<br>

## what it does

halosampler is a vst3 that lives on your master track in fl studio. give it a youtube or soundcloud link and it pulls the audio in, tells you the bpm and key, lets you cut it up, and hands it to fl as a plain wav you can drag straight into the channel rack or playlist.

- **links in** &nbsp; youtube and soundcloud links download as wav. anything you've grabbed before loads instantly from your library.
- **edit** &nbsp; select, trim, reverse, fade in / out, normalize, volume, undo.
- **speed and pitch, separately** &nbsp; speed changes tempo without touching the key. pitch changes the key without touching the tempo. use both for the slowed / sped-up sound.
- **drag to fl** &nbsp; drag the box (or a selection straight off the waveform) onto the channel rack for a sampler, or onto the playlist for an audio clip. every edit is saved as a new file, so samples already in your project never change.
- **bpm / key** &nbsp; tempo with half and double time, key with camelot and relative key, and a live mode that listens to whatever is playing through the mixer track.
- **type beat videos** &nbsp; cover image + beat into an mp4 in 720p, 1080p, 1440p, 4k, square or shorts, with an optional "uploaded in hd @ halosampler" watermark. title, description and tags are written for you.
- **history** &nbsp; everything you've loaded, one click to bring it back.

<br>

## install

1. grab [`halosampler-windows.zip`](https://github.com/nulean/halosampler/raw/main/release/halosampler-windows.zip)
2. close fl studio
3. copy the `halosampler.vst3` folder into `C:\Program Files\Common Files\VST3`
4. in fl: options › manage plugins › find installed plugins
5. open the mixer, click the master track, add halosampler to a slot

windows 10 / 11, 64-bit, fl studio 20 or newer.

<br>

## first run

the first time you open it, halosampler shows a one-time setup screen. hit **build** and it downloads three free tools into `Documents\halosampler\bin`:

| tool | what it's for | from |
| --- | --- | --- |
| yt-dlp | downloads the audio | [github.com/yt-dlp/yt-dlp](https://github.com/yt-dlp/yt-dlp) |
| ffmpeg | converts to wav / mp3, makes the videos | [github.com/yt-dlp/FFmpeg-Builds](https://github.com/yt-dlp/FFmpeg-Builds) |
| deno | youtube needs a javascript runtime now | [github.com/denoland/deno](https://github.com/denoland/deno) |

each file comes from that project's official github release and is checked against the sha-256 checksum the project publishes. if it doesn't match, it's deleted and never run. it's about 200 mb, once.

rather do it yourself? put `yt-dlp.exe`, `ffmpeg.exe`, `ffprobe.exe` and `deno.exe` in that folder and halosampler just uses them.

<p align="center">
  <img src="docs/setup.png" width="32%" alt="one-time setup">
  <img src="docs/settings.png" width="32%" alt="settings">
  <img src="docs/history.png" width="32%" alt="history">
</p>

<br>

## using it

- copy a link and hit **paste**, or click the empty link box and it fills itself from your clipboard (fl keeps ctrl+v for itself)
- click the waveform to play from there, drag on it to select
- grab inside a selection to drag just that part out to fl
- **trim** crops to the selection, double-click clears it
- double-click any slider to reset it
- click the dashed box to load a file from your pc, or drop audio anywhere on the plugin
- the arrow next to the link box turns into × while downloading, to cancel

<br>

## type beat videos

open the **video** tab, drop a cover image on the plugin, fill in who it's a type beat for and the beat name, pick a resolution and hit **make video**. the mp4 lands in `Documents\halosampler\exports\videos`, named after your title.

youtube doesn't let outside apps fill in its upload page, so **open youtube upload** walks you through it in three clicks: it opens the upload page and copies the title, then copies the description, then the tags. tip: anything you reuse every time can go in youtube studio › settings › upload defaults.

<br>

## when youtube says "confirm you're not a bot"

youtube does this to some connections, not to everyone. halosampler tries five different ways before giving up (ipv4, a few different youtube clients). if it still fails, settings › **update yt-dlp** fixes most things. last resort: settings › youtube login lets yt-dlp use the youtube login from your browser. it's off by default, and using an account with yt-dlp can get that account flagged, so use a spare one.

everything the downloader does is written to `Documents\halosampler\log.txt` (settings › open log).

<br>

## building

halosampler is plain [juce](https://juce.com) 7.0.12 + cmake. cmake fetches juce for you.

**on windows (visual studio 2022)**

```
cmake -S . -B build
cmake --build build --config Release
```

**cross-compiling from linux (mingw-w64)**

```
sudo apt install g++-mingw-w64-x86-64-posix cmake ninja-build \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libasound2-dev
cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build-win
```

the plugin ends up in `build*/halosampler_artefacts/Release/VST3/`. on linux the same project also builds a standalone app, handy for testing the ui.

```
Source/
  Analysis      bpm (spectral flux + autocorrelation) and key (chroma + key profiles)
  Engine        downloads, tools, library, edits, export, video
  PluginProcessor   audio pass-through, preview playback, live capture
  PluginEditor  the whole ui
ThirdParty/     signalsmith stretch (time-stretch / pitch-shift)
```

<br>

## a note on samples

downloading from youtube is against youtube's terms, and sampling something you don't have the rights to is a copyright problem the moment you sell or release it. halosampler is a tool. clear your samples.

<br>

## credits

- [juce](https://github.com/juce-framework/JUCE) (gpl-3.0)
- [signalsmith stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch) (mit)
- [yt-dlp](https://github.com/yt-dlp/yt-dlp), [ffmpeg](https://ffmpeg.org), [deno](https://deno.com), downloaded at runtime, not bundled

<br>

## license

gpl-3.0, see [LICENSE](LICENSE).

<br>

<p align="center">
  made by <a href="https://soundcloud.com/nulea">nulea</a>
</p>
