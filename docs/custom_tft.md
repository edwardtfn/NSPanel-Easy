# Custom backgrounds and pictures

You can build the panel's display file (TFT) with your own background, or with other pictures of the display,
without installing the Nextion Editor or any other tool.
GitHub builds it for you in your own copy (fork) of NSPanel Easy, for every new release,
and your panel downloads it by itself, like the official TFT files.

Table of contents:

- [What you can change](#what-you-can-change)
- [Requirements](#requirements)
- [Set it up](#set-it-up)
  - [1. Fork the repository](#1-fork-the-repository)
  - [2. Add your pictures](#2-add-your-pictures)
  - [3. Check the build](#3-check-the-build)
  - [4. Point your panel to your TFT files](#4-point-your-panel-to-your-tft-files)
- [New releases](#new-releases)
- [Building by hand](#building-by-hand)
- [Going back to the official TFT](#going-back-to-the-official-tft)
- [Troubleshooting](#troubleshooting)

## What you can change

The display pictures are built from the picture sources in [`hmi/dev/pics`](https://github.com/edwardtfn/NSPanel-Easy/tree/main/hmi/dev/pics).
You replace a source with your own picture of the same size, and every display picture built from it changes with it:

| Source | Size (width x height) | Used for |
| :- | :-: | :- |
| `background/background_dark_landscape.png` | 480x320 | Background of the dark theme, landscape models (EU and US landscape) |
| `background/background_dark_portrait.png` | 320x480 | Background of the dark theme, US portrait model |
| `background/background_light_landscape.png` | 480x320 | Background of the light theme, landscape models |
| `background/background_light_portrait.png` | 320x480 | Background of the light theme, US portrait model |

The background is also behind the buttons, sliders and other pictures drawn on it,
so they all change with it (for example, the waves of the default background, with their purple, on the climate page too).
Backgrounds must be opaque (no transparency).

The other folders of [`hmi/dev/pics`](https://github.com/edwardtfn/NSPanel-Easy/tree/main/hmi/dev/pics) hold the pictures drawn over the background
(slider bars, buttons, weather icons, and so on), and can be replaced in the same way, at the same size.
[`mapping.yaml`](https://github.com/edwardtfn/NSPanel-Easy/blob/main/hmi/dev/pics/mapping.yaml) shows where each one is used.
Do not replace the files in the `landscape` and `portrait` folders: they are built from the others.

> [!TIP]
> Text colors do not need a custom TFT: they are set by the `THEME_DARK_COLOR_PCO_*` [substitutions](substitutions.md).

The light theme is still under construction.

## Requirements

- A free [GitHub account](https://docs.github.com/en/get-started/start-your-journey/creating-an-account-on-github).
- NSPanel Easy firmware with the [Upload TFT add-on](addon_upload_tft.md), included by default.
- A release that supports custom pictures: the build tells you when a release is too old.

## Set it up

### 1. Fork the repository

1. Open [NSPanel Easy on GitHub](https://github.com/edwardtfn/NSPanel-Easy) and select **Fork**, then **Create fork**.
   Keep the repository name `NSPanel-Easy`.
2. In your fork, open the **Actions** tab and select **I understand my workflows, go ahead and enable them**.
   GitHub turns off the workflows of a new fork until you do this.

### 2. Add your pictures

Your pictures go in a folder `custom/pics` of your fork, with the same path they replace in `hmi/dev/pics`.
For example, your dark background for the landscape models goes in `custom/pics/background/background_dark_landscape.png`.

On the GitHub website:

1. In your fork, select **Add file** and **Upload files**.
2. Drag your picture in, and name it with its full path, such as `custom/pics/background/background_dark_landscape.png`.
   (Or upload it, then rename it with **Edit**, typing the path in the file name.)
3. Select **Commit changes**.

Add a picture for each model you have: landscape for the EU and US landscape models, portrait for the US portrait model.

### 3. Check the build

Adding your pictures starts the **Build custom TFT** workflow, in the **Actions** tab of your fork.
It builds the TFT files of the latest release with your pictures, which takes a few minutes.

When it finishes, its summary shows the substitution for the next step.
Its TFT files are also attached to the run, if you want to upload one to the display yourself.

If it fails, the error at the top of the run says why. See [Troubleshooting](#troubleshooting).

### 4. Point your panel to your TFT files

Add this to the `substitutions` of your panel's YAML file, with your GitHub user name in place of `<your-user>`:

```yaml
substitutions:
  nextion_update_base_url: "https://raw.githubusercontent.com/<your-user>/NSPanel-Easy/custom-v${version}/hmi"
```

Keep `${version}` as it is: the firmware fills in its own version, so it always gets the TFT files built for it.

Install the firmware, then press **Update TFT display** on the device page in Home Assistant
(or wait for the automatic TFT update, when your TFT version differs from the firmware's).

## New releases

Once a day, the workflow checks for a new NSPanel Easy release and builds it with your pictures,
so the TFT files are usually ready before you update the firmware.

If you update the firmware before they are built, the TFT update fails and the panel keeps its current TFT.
[Build it by hand](#building-by-hand), then press **Update TFT display**.

Your fork keeps the TFT files of the 3 newest releases (`custom-v...` tags); older ones are removed.

> [!NOTE]
> Keep your fork up to date with **Sync fork** on its main page, at least from time to time,
> so it has the latest version of the workflow. Your `custom` folder is yours only, so syncing never conflicts with it.
>
> GitHub turns off scheduled workflows in repositories with no activity for 60 days, and sends you an e-mail.
> Turn the workflow back on from the **Actions** tab, or build by hand after each update.

## Building by hand

1. In your fork, open the **Actions** tab and select **Build custom TFT**.
2. Select **Run workflow**.
3. Leave **Release to build** empty for the latest release, or type a release version, such as `2026.12.3`.
4. Select **Run workflow**.

A release built by hand is always rebuilt, even when its TFT files exist already.

## Going back to the official TFT

Remove `nextion_update_base_url` from your substitutions, install the firmware,
and press **Update TFT display**.

## Troubleshooting

| Error | What to do |
| :- | :- |
| `Add your pictures to custom/pics first` | The folder `custom/pics` is missing or empty, or the pictures are in another folder. |
| `no picture with this path in hmi/dev/pics of this release` | The path or the file name has a typo. Compare it with [`hmi/dev/pics`](https://github.com/edwardtfn/NSPanel-Easy/tree/main/hmi/dev/pics) (names are case sensitive). |
| `... must be 480x320 like the picture it replaces` | Resize your picture to the size given in the message. |
| `backgrounds must be opaque` | Remove the transparency of your background (for example, flatten it on a color in your image editor). |
| `only PNG pictures are supported` | Save your picture as PNG (a JPEG renamed to `.png` is not enough). |
| `these folders are generated` | Replace the picture sources instead (see [What you can change](#what-you-can-change)). |
| `This release is too old for custom pictures` | Build a newer release. |
| `Your pictures did not change any picture of the display` | Your pictures are the same as the release's. |
| The TFT update fails on the panel | Check that the run finished, that `<your-user>` in the substitution is right, and that your fork is public. |
