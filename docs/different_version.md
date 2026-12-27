# Guide to Using Different Versions of This Project

## Introduction

This guide provides instructions on how to switch between different versions for each component of this project:
Blueprint, ESPHome, and Nextion TFT, allowing users to access the development version (`dev`) or previous versions.

<!-- markdownlint-disable MD028 -->
> [!NOTE]
> This guide is for advanced users only.
> To update your panel to the latest version, follow [Update NSPanel Easy](howto.md#update-nspanel-easy) instead.

> [!WARNING]
> Use non-main versions at your own risk. Only the `main`/latest release is officially supported.

> [!IMPORTANT]
> Ensure all three components (Blueprint, ESPHome, TFT) are synchronized at the same version for system stability.
<!-- markdownlint-enable MD028 -->

## Suggested Update Order

1. **ESPHome**: Start with ESPHome for its straightforward update process.
2. **TFT**: Then proceed with Nextion TFT.
3. **Blueprint**: Finally, update Blueprint, as it requires more manual effort and careful handling.

## Finding Available Versions

For available versions and branches, visit: [NSPanel Easy Tags](https://github.com/edwardtfn/NSPanel-Easy/tags).
Take note of the branch (`dev` or `main`) or version name exactly as it is published, as this is case-sensitive.

> [!NOTE]
> **Understanding Tags in GitHub**
> Tags on GitHub mark specific versions of a project, akin to bookmarks.
> They're created for each new release, allowing easy access to different project stages.

### Special Versions

- **latest**: The latest release. This is the version used by the [installation guide](install.md).
- **dev**: The development version, containing the latest code but potentially unstable.
  It needs a few extra settings, described in [Using the development version (`dev`)](#using-the-development-version-dev).
- **main**: The default branch, typically containing the latest intended code (may be ahead of the latest tagged release).

> [!NOTE]
> When using `dev`, report findings in the [issues](https://github.com/edwardtfn/NSPanel-Easy/issues) section, clearly stating the version.
>
> **Please do not report issues related to old released versions.**

## Instructions

### For ESPHome Component

1. Open your device's YAML config and find the key `ref:`, which is under `remote_package:` in the `packages:` area:

    ![Image](pics/esphome_dashboard_yaml_ref_main.png)

2. Change the value of `ref:` to the version you want to install, like `ref: v2026.9.12`:

    ```yaml
    packages:
      remote_package:
        url: https://github.com/edwardtfn/NSPanel-Easy
        ref: v2026.9.12
    ```

    For `dev`, also follow [Using the development version (`dev`)](#using-the-development-version-dev).

3. Save your settings and then install it.

<!-- markdownlint-disable MD028 -->
> [!IMPORTANT]
> Older versions may require `arduino` framework.
> Please refer to this guide for setting the framework properly: [Change framework](customization.md#frameworks)

> [!WARNING]
> Older versions of the components may not be compatible with the latest ESPHome compiler or Home Assistant.
>
> Ensure you are using a compatible version of Home Assistant and the compiler when working with older project versions to avoid potential issues.
> For guidance on minimum requirements, see our [Version compatibility matrix](version_compatibility.md) policy.
<!-- markdownlint-enable MD028 -->

### For Nextion TFT Component

> [!NOTE]
> The TFT version is automatically matched to your ESPHome version—no manual version selection is required.
> The development version is the exception: see [Using the development version (`dev`)](#using-the-development-version-dev).

1. Go to your device's page under **Settings** > **Devices & services** > **ESPHome**.
2. On the **Configuration** group, press **Display update** and wait for the upload to complete. The system will automatically find the right TFT file for the ESPHome version you are running.

### For Blueprint Component

1. Use your preferred code editor to edit the blueprint file under `/config/blueprints/automation/edwardtfn/nspanel_easy_blueprint.yaml`.
2. Go to the GitHub repository and select the [branch (`main` or `dev`)](https://github.com/edwardtfn/NSPanel-Easy/branches)
or the [tag](https://github.com/edwardtfn/NSPanel-Easy/tags) (for previous versions) you want to use.
3. Find the file `nspanel_easy_blueprint.yaml` in the root of the branch/tag, then click on it to open the file content visualization.
4. Click the button "**Copy raw file**" in the top right area of the code box. This will copy the entire code to the clipboard.
5. Go back to your code editor in Home Assistant and replace the entire old code by the one in your clipboard (typically CTRL+A & CTRL+V).
6. Go to **Developer Tools**, select the tab **YAML** and click the button to reload **AUTOMATIONS**.

## Using the development version (`dev`)

On `dev`, the version number is still the one of the latest release, as it only changes when a new version is released.
Some parts of the project use that number to find their files, so changing `ref:` alone is not enough:

- The C++ part of the firmware (the `nspanel_easy` external component) is downloaded from the release tag.
  Code from `dev` that needs a newer C++ part fails to compile, with errors like `'...' was not declared in this scope`.
- The TFT file is downloaded from the release tag, so the panel keeps the TFT of the latest release.

### ESPHome

Set `ref: dev` in your remote package and add `ref_name: dev` to your substitutions, so the external component comes from `dev` too:

```yaml
substitutions:
  # Use the development version (dev) - remove when going back to a release
  ref_name: dev
  nextion_update_base_url: https://raw.githubusercontent.com/edwardtfn/NSPanel-Easy/dev/hmi

packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    ref: dev
    refresh: 300s
    files:
      - nspanel_esphome.yaml # Basic package
      # Keep your optional add-on packages unchanged
```

- `dev` changes often. `refresh: 300s` makes ESPHome download the newest `dev` when you install after 5 minutes or more since the last download.
- The **Firmware** line of the [status page](error_initializing.md) shows the commit the firmware was built from after the version
  (e.g. `2026.12.0+3021766`), so you can tell which `dev` code a panel runs. It is the commit of the external component, so it needs `ref_name: dev`.
- If you build from a fork, set `url:` to your fork, add `ref_url:` with your fork's URL to the substitutions,
  point `nextion_update_base_url` to your fork's `hmi` folder (e.g. `https://raw.githubusercontent.com/<your-user>/NSPanel-Easy/dev/hmi`),
  and keep your fork up to date with `dev`.
  Otherwise, prefer `https://github.com/edwardtfn/NSPanel-Easy`, as a fork only has the changes you last synced.

### TFT

The `nextion_update_base_url` substitution above makes the panel download the TFT from `dev`.
If your YAML sets `nextion_update_url`, remove it (or leave it empty), as it takes priority over `nextion_update_base_url`
(see [Upload TFT add-on](addon_upload_tft.md#nextion_update_url-behaviour)).
After installing the firmware, press **Display update** (see [For Nextion TFT Component](#for-nextion-tft-component)), as the automatic update keeps the TFT of the release.

The TFT from `dev` has the development version number `9999.99.9`, and the automatic TFT update never replaces it.
Press **Display update** again whenever you want the newest TFT from `dev`.

To tell which TFT a panel runs, the **Display** line of the [status page](error_initializing.md) shows the display source the TFT was built from
in place of the version (e.g. `dev+5f1c2a9`). With `ref_name: dev`, the firmware knows the display source it was built from too,
so the **Firmware** line is orange (`TFT differs`) when the TFT was built from another one: then press **Display update**.
The TFT files on `dev` are built a few minutes after each change, so right after a change the TFT may still be the previous one.

In Home Assistant, the diagnostic sensors **Version - Firmware** and **Version - TFT** of the panel show the same values as the status page.
The firmware version in the device information of Home Assistant keeps the plain version number (e.g. `2026.12.0`), as the Blueprint uses it to check the compatibility.

### Blueprint

Use the Blueprint from the `dev` branch, as described in [For Blueprint Component](#for-blueprint-component).

### Testing a pull request

Each pull request that changes the firmware, the TFT or the Blueprint gets a comment titled **How to test this PR**,
with the settings and links for the parts it changes. It is written automatically and updated when the pull request changes.
It uses the reference `pull/<number>/head` in place of `dev`, which also works for pull requests from forks.

### Going back to a release

1. Remove the `ref_name`, `ref_url` (if added) and `nextion_update_base_url` substitutions.
2. Set `ref:` back to `latest` (or the version you want) and install the firmware.
   If you used a fork, also set `url:` back to `https://github.com/edwardtfn/NSPanel-Easy`.
3. Press **Display update**, as the automatic update does not replace the development TFT.
4. Install the Blueprint of the same release, as described in [For Blueprint Component](#for-blueprint-component).
   If you imported the Blueprint of a pull request, do not use **Re-import blueprint** for this: it downloads the one of the pull request again.

## Additional Notes

- Please note that the images provided in this guide might become outdated as the project evolves.
It's always a good idea to refer to the latest version of the project for current details.
- For the most up-to-date information and updates,
refer to the [project's documents](index.md)
and check the [issues](https://github.com/edwardtfn/NSPanel-Easy/issues)
sections on our GitHub repository.
