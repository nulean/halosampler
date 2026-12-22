<p align="center">
  <img src="docs/banner.png" width="560" alt="halosampler">
</p>

<p align="center">
  a soft little sampler for your daw<br>
  paste a link, chop it, drag it in
</p>

<p align="center">
  download for &nbsp;
  <a href="https://github.com/nulean/halosampler/raw/main/release/halosampler-windows.zip"><b>windows</b></a>
  &nbsp;·&nbsp;
  <a href="../../releases/latest"><b>macos</b></a>
  &nbsp;·&nbsp;
  <a href="../../releases/latest"><b>linux</b></a>
</p>

<p align="center">
  <a href="#install">install</a>
  &nbsp;·&nbsp;
  <a href="#using-it">using it</a>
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

halosampler is a plugin that lives on your master track. it runs on windows, macos and linux, in fl studio, ableton live, logic, reaper, bitwig and anything else that loads vst3 or au. give it a youtube or soundcloud link and it pulls the audio in, tells you the bpm and key, lets you cut it up, and hands it over as a plain wav you can drag straight into your project.

- **links in** &nbsp; youtube and soundcloud links download as wav. anything you've grabbed before loads instantly from your library.
- **edit** &nbsp; select, trim, reverse, fade in / out, normalize, volume, undo.
- **speed and pitch, separately** &nbsp; speed changes tempo without touching the key. pitch changes the key without touching the tempo. use both for the slowed / sped-up sound.
- **drag it in** &nbsp; drag the box (or a selection straight off the waveform) onto a track. in fl, the channel rack gives you a sampler and the playlist gives you an audio clip. every edit is saved as a new file, so samples already in your project never change.
- **bpm / key** &nbsp; tempo with half and double time, key with camelot and relative key, and a live mode that listens to whatever is playing through the mixer track.
- **type beat videos** &nbsp; cover image + beat into an mp4 in 720p, 1080p, 1440p, 4k, square or shorts, with an optional "uploaded in hd @ halosampler" watermark. title, description and tags are written for you.
- **history** &nbsp; everything you've loaded, one click to bring it back.

<br>

## install

grab your version from the links up top, close your daw, then:

| | copy | into |
| :-- | :-- | :-- |
| **windows** | `halosampler.vst3` | `C:\Program Files\Common Files\VST3` |
| **macos** | `halosampler.vst3` | `~/Library/Audio/Plug-Ins/VST3` |
| **macos** (logic, garageband) | `halosampler.component` | `~/Library/Audio/Plug-Ins/Components` |
| **linux** | `halosampler.vst3` | `~/.vst3` |

rescan plugins and put halosampler on the master track. in fl that's options › manage plugins › find installed plugins.

**macos only:** halosampler isn't notarized by apple, so macos blocks it until you paste this into terminal once:

```
xattr -dr com.apple.quarantine \
  ~/Library/Audio/Plug-Ins/VST3/halosampler.vst3 \
  ~/Library/Audio/Plug-Ins/Components/halosampler.component
```

the mac and linux downloads also have a standalone app, for using it without a daw. pro tools isn't supported, it only loads aax plugins.

**needs** &nbsp; windows 10 / 11 64-bit &nbsp;·&nbsp; macos 10.13+, intel or apple silicon &nbsp;·&nbsp; linux x86-64, ubuntu 22.04 / debian 12 / fedora 36 or newer

<br>

## first run

the first time you open it, halosampler shows a one-time setup screen. hit **build** and it downloads its free tools into `Documents/halosampler/bin`:

| tool | what it's for | from |
| :-- | :-- | :-- |
| yt-dlp | downloads the audio | [github.com/yt-dlp/yt-dlp](https://github.com/yt-dlp/yt-dlp) |
| ffmpeg | converts to wav / mp3, makes the videos | [yt-dlp/FFmpeg-Builds](https://github.com/yt-dlp/FFmpeg-Builds) on windows, [ffmpeg-static](https://github.com/eugeneware/ffmpeg-static) on macos / linux |
| deno | youtube needs a javascript runtime now | [github.com/denoland/deno](https://github.com/denoland/deno) |

each file is checked against a sha-256 checksum before it's used: the one the project publishes, or for ffmpeg-static, which doesn't publish any, one that's written into the source. if it doesn't match, it's deleted and never run. it's 130 to 200 mb, once. tools you already have (homebrew, apt...) get used instead.

rather do it yourself? put `yt-dlp`, `ffmpeg`, `ffprobe` and `deno` in that folder (with `.exe` on windows) and halosampler just uses them.

<p align="center">
  <img src="docs/setup.png" width="32%" alt="one-time setup">
  <img src="docs/settings.png" width="32%" alt="settings">
  <img src="docs/history.png" width="32%" alt="history">
</p>

<br>

## using it

- copy a link and hit **paste**, or click the empty link box and it fills itself from your clipboard (fl keeps ctrl+v for itself)
- click the waveform to play from there, drag on it to select
- grab inside a selection to drag just that part out
- **trim** crops to the selection, double-click clears it
- double-click any slider to reset it
- click the dashed box to load a file from your pc, or drop audio anywhere on the plugin
- the arrow next to the link box turns into × while downloading, to cancel

<br>

## type beat videos

open the **video** tab, drop a cover image on the plugin, fill in who it's a type beat for and the beat name, pick a resolution and hit **make video**. the mp4 lands in `Documents/halosampler/exports/videos`, named after your title.

youtube doesn't let outside apps fill in its upload page, so **open youtube upload** walks you through it in three clicks: it opens the upload page and copies the title, then copies the description, then the tags. tip: anything you reuse every time can go in youtube studio › settings › upload defaults.

<br>

## when youtube says "confirm you're not a bot"

youtube does this to some connections, not to everyone. halosampler tries five different ways before giving up (ipv4, a few different youtube clients). if it still fails, settings › **update yt-dlp** fixes most things. last resort: settings › youtube login lets yt-dlp use the youtube login from your browser. it's off by default, and using an account with yt-dlp can get that account flagged, so use a spare one.

everything the downloader does is written to `Documents/halosampler/log.txt` (settings › open log).

<br>

## building

halosampler is plain [juce](https://juce.com) 7.0.12 + cmake. cmake fetches juce for you.

<details>
<summary><b>windows (visual studio 2022) or macos (xcode)</b></summary>

```
cmake -S . -B build
cmake --build build --config Release
```

</details>

<details>
<summary><b>linux</b></summary>

```
sudo apt install build-essential cmake ninja-build libcurl4-openssl-dev \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxext-dev \
  libfreetype-dev libfontconfig1-dev libasound2-dev
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

</details>

<details>
<summary><b>windows build from linux (mingw-w64)</b></summary>

```
sudo apt install g++-mingw-w64-x86-64-posix cmake ninja-build \
  libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libfreetype-dev libasound2-dev
cmake -S . -B build-win -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
cmake --build build-win
```

</details>

<br>

the plugin ends up in `build*/halosampler_artefacts/Release/`. publishing a release on github builds all three systems and attaches them.

```
Source/
  Analysis         bpm (spectral flux + autocorrelation) and key (chroma + key profiles)
  Engine           downloads, tools, library, edits, export, video
  PluginProcessor  audio pass-through, preview playback, live capture
  PluginEditor     the whole ui
ThirdParty/        signalsmith stretch (time-stretch / pitch-shift)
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
