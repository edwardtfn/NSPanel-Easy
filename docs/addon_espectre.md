# Add-on: ESPectre motion detection

## Description

This add-on enables the use of your panel's Wi-Fi traffic to act as a motion sensor using the
ESPectre component built into ESPHome. See [ESPectre.dev](https://espectre.dev) for details on how the module works and for its license conditions.

By default, ESPectre works only as a motion sensor in Home Assistant, and motion does not wake the display.
To wake the display when motion is detected, set `espectre_wake_on_motion` to `"true"`.
To switch a relay with motion, set `espectre_motion_relay` to `"1"` or `"2"`. The panel controls it by itself, so it also works when Home Assistant is not available.
To show motion on the display, select the panel's `ESPectre Motion` entity in one of the home page chips in the Blueprint.
The panel recognizes its own motion sensor and drives that chip by itself, so it also works when Home Assistant is not available.

For best results you will need to make adjustments in _Home Assistant > Settings > Devices > ESPHome_ for each panel and calibrate with no-one in the room.

### Attention

1. The NSPanel is capable of running this add-on in addition to everything else it is doing.
   Be kind to it and keep an eye on the image size when building. If you have too many add-ons, you might need to choose.
   It is particularly demanding to use Bluetooth at the same time as Wi-Fi motion detection, as they share the same radio and airtime.
   The tweaks documented below make some necessary compromises to allow both to work together, but the combination is not recommended.
2. Earlier versions of this add-on showed motion on the status icon (chip) of **relay 2**, instead of the relay state.
   The relay 2 chip now shows the relay state again. To show motion, use a home page chip (see above).
   If you set a motion icon for relay 2 in the Blueprint for this add-on, change it back in the relay 2 settings.
3. Do not select a relay for `espectre_motion_relay` that is used by another add-on, such as [Cover](addon_cover.md) or [Climate](addon_climate.md).

## Requirements

ESPHome 2026.11.0 or later, which includes the ESPectre component.

> [!NOTE]
> Earlier versions of this add-on used ESPectre as an external component. After updating, Home Assistant may show
> a repair for the ESPectre diagnostic sensors, as their unit changed from `pkt/s` to `pps`. It only asks what to do with
> the old statistics of these sensors.

## Installation

Add the reference to `addon_espectre` in your ESPHome settings in the `packages` section after the `remote_package` (base code), as shown below:

```yaml
substitutions:
  # Settings - Editable values
  device_name: "YOUR_NSPANEL_NAME"
  friendly_name: "Your panel's friendly name"
  wifi_ssid: !secret wifi_ssid
  wifi_password: !secret wifi_password
  language: en      # Language code - see docs/localization.md for all supported codes

##### My customization - Start #####
##### My customization - End #####

# Basic and optional configurations
packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    ref: latest
    refresh: 300s
    files:
      - nspanel_esphome.yaml # Basic package
      # Optional add-on configurations
      - esphome/nspanel_esphome_addon_espectre.yaml
```

## Configuration

The following keys are available to be used in your `substitutions`. All values must be delimited with `""`:

<!-- markdownlint-disable MD013 MD033 -->
| Key | Required | Supported values | Default | Description |
| :- | :-: | :-: | :-: | :- |
| espectre_detection_algorithm | no | "high_accuracy" or "lightweight" | "high_accuracy" | see ESPectre docs |
| espectre_traffic_generator_mode | no | "ping", "dns", "dns_tcp", "wifi_raw" or "external" | "wifi_raw" | "external" if using ESPectre App as traffic generator |
| espectre_quiet_boot_log | no | "false" or "true" | "false" | "true" holds back the status line of ESPectre in the log until the boot completes. Sensing itself is not delayed |
| espectre_wake_on_motion | no | "true" or "false" | "false" | "true" wakes the display on motion. With "false", the ESPectre Motion sensor keeps working |
| espectre_motion_relay | no | "0", "1" or "2" | "0" | Relay switched on when motion is detected, and off after `espectre_motion_relay_off_delay` once motion clears. "0" disables it. The relay can still be switched by hand or from Home Assistant, until the next change of motion |
| espectre_motion_relay_off_delay | no | ESPHome time, e.g. "30s" or "5min" | "1min" | How long the motion relay stays on after motion clears. New motion during this time keeps it on |
| temp_self_heating_boot | no | Number, in `temp_units` | "1.6" (°C) or "2.9" (°F) | Warm-up of the panel's temperature reading after a boot, which ESPectre makes larger. "0" disables its compensation. See [Temperature](#temperature) |
<!-- markdownlint-enable MD013 MD033 -->

`espectre_ref` and `espectre_direct_api` are no longer used, and can be removed from your settings.

### Temperature

ESPectre keeps the Wi-Fi busy, which warms the panel: its temperature reading rises by about 1.6 °C (2.9 °F) in the hour after each boot, and then stays there.
Set the Temperature Correction in the Blueprint (or use the calibration) for the warmed-up panel, including this offset, as for any panel.
During the hour after a boot, when that correction alone reads too low, the add-on compensates the warm-up still missing by default,
with the [self-heating compensation](blueprint.md#self-heating-compensation-experimental) (`temp_self_heating_boot`).
A panel that has warmed up reads the same with or without it.
To turn the compensation off, set `temp_self_heating_boot: "0"` in your `substitutions`.

## Entities

| Entity | Type | Description |
| :- | :- | :- |
| ESPectre Motion | Binary sensor | Motion detected. Switches the relay selected with `espectre_motion_relay`, and wakes up the display when `espectre_wake_on_motion` is `"true"`. |
| Calibration Active | Binary sensor | On while ESPectre calibrates. |
| Movement Score | Sensor | The current movement level. |
| Motion Threshold, Motion On Hits, Motion Off Hits | Number | Detection tuning. |
| CSI Traffic Source, Detection Profile, CSI Packet Spacing | Select | Traffic and detection settings. |
| Sensing Enabled | Switch | Turns the detection on or off. Kept over restarts. |
| Recalibrate | Button | `lightweight`: calibrates to the room again (leave it empty). `high_accuracy` (default): restores the default threshold, losing a tuned one. |
| Generator Rate, Traffic TX/RX Rate, CSI Accepted Rate, CSI Temporal Occupancy, WiFi RSSI | Sensor (diagnostic) | Traffic diagnostics. |
| Refresh Diagnostics | Button (diagnostic) | Updates the diagnostic sensors. |

Sensing stops during OTA and TFT uploads. Both end with a restart, after which sensing resumes when "Sensing Enabled" is on.
A failed or aborted OTA does not restart the panel by itself, so the panel restarts to bring ESPectre back.

## Blueprint settings

To show motion on the display, select the panel's `ESPectre Motion` entity in one of the home page chips, with a visible icon and colour,
`mdi:motion-sensor` and `cyan` for example.

The Blueprint recognizes the panel's own motion sensor (the binary sensor of the device with the `motion` device class) and tells the panel.
If the panel has other motion sensors, it takes the one whose entity ID ends with `_espectre_motion`, and otherwise the chip stays driven by Home Assistant.
From then on, the chip follows motion directly on the panel, also when Home Assistant is not available, and keeps its icon and colour over restarts.
This needs a Blueprint run with the panel connected, after the chip is set.

## Traffic sources and several devices

> [!IMPORTANT]
> How ESPectre gets the traffic it measures, and how to set it up with several panels or other ESPectre devices, is covered by the
> [ESPHome ESPectre component documentation](https://esphome.io/components/espectre/#traffic-sources) and by [ESPectre.dev](https://espectre.dev).
> Read them before changing `espectre_traffic_generator_mode`, for example to `"external"`, to share one traffic stream between several devices.

### Placement

By default, each panel measures the link to your router or access point, so the router's position affects where motion is detected.
With [two-device sensing](https://esphome.io/components/espectre/#two-device-sensing), one panel sends its traffic directly to another one,
so you choose both ends of the link independently of the router's position.
See the [ESPectre placement guide](https://espectre.dev/guides/placement/) for how to place the devices and test the result.

### Network load

> [!WARNING]
> ESPectre puts a constant load on your Wi-Fi and network devices: by default, each panel sends its own stream of about 100 packets per second
> to your router or access point, all the time, and every added ESPectre device adds another stream.
> Users running ESPectre on NSPanels have seen performance issues from about 3 panels, and a router that could not handle 7 panels
> ([discussion](https://github.com/edwardtfn/NSPanel-Easy/pull/840#issuecomment-7304595317)).
> The limit depends mostly on your router and access points, so it can be lower or higher in your network.
>
> With more than a couple of ESPectre devices, consider one of these:
>
> - The [ESPectre Traffic Generator app](https://espectre.dev/guides/home-assistant/#ha-traffic-generator) for Home Assistant, with the panels in external mode:
>   one multicast stream is shared by all devices, instead of one per device. On Home Assistant OS, its diagnostics are useful anyway.
> - Sending each panel's traffic to another host that can take the load, instead of the router: add `traffic_generator_target_ip`
>   under `espectre:` in your panel's YAML, and set `espectre_traffic_generator_mode` to `"ping"`, `"dns"` or `"dns_tcp"`, with a host that answers it.
>   It cannot be used with the default `"wifi_raw"` mode (see [traffic sources](https://esphome.io/components/espectre/#traffic-sources)).

## Bluetooth coexistence

This combination has been tested successfully, but for reliable long-term use a dedicated Bluetooth proxy device is recommended.

This tweak shares airtime without Bluetooth taking too long for its scans and disrupting ESPectre.

```yaml
esp32:
  framework:
    type: esp-idf
    sdkconfig_options:
      CONFIG_ESP_COEX_SW_COEXIST_ENABLE: n
      # With Wi-Fi enabled, software_coexistence: false only stops ESPHome from requesting software coexistence,
      # ESP-IDF still enables it by default when Wi-Fi and Bluetooth are both in use, so this sdkconfig option is needed.

esp32_ble_tracker:
  software_coexistence: false
  scan_parameters:
    interval: 100ms
    window: 5ms
```

## Image size

Tested with `ESPHome 2026.9.1`, `ESPectre 3.0.0` and `NSPanel-Easy 2026.10.0`, with ESPectre as an external component.
The component built into ESPHome 2026.11.0 is smaller: in the CI build of this add-on, it uses about 137 kB less flash
and 4.5 kB less RAM.

### Summary

<!-- markdownlint-disable MD013 MD033 -->
| Addon(s) | Image | RAM | Flash | Impact |
| :- | :-: | :-: | :-: | :- |
| base package | | | | |
| + ESPectre | 1391455 | 39.9% | 75.8% | easily within capacity on both RAM and Flash |
| + ESPectre + climate + climate_backup | 1413351 | 40.5% | 77.0% | minimal increase to RAM or Flash |
| + ESPectre + climate + climate_backup + Bluetooth Proxy | 1813615 | 77.2% | 98.8% | RAM is still OK but very little remaining margin on Flash |
<!-- markdownlint-enable MD013 MD033 -->

> [!NOTE]
> As both the ESPectre code and the base package gain new features over time, the image size is likely to grow and eventually make ESPectre/Bluetooth Proxy coexistence impossible.

### ESPectre

```yaml
substitutions:
  wakeup_with_button_press: true
packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    files:
      - nspanel_esphome.yaml # Base package
      - esphome/nspanel_esphome_addon_display_light.yaml
      - esphome/nspanel_esphome_addon_espectre.yaml
```

Image size: 1391455 bytes, RAM: 39.9%, Flash: 75.8%

### ESPectre and climate_backup

```yaml
substitutions:
  wakeup_with_button_press: true
  backup_heater_relay: "1"
  backup_cooler_relay: "0"
  climate_backup_delay: "3"
packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    files:
      - nspanel_esphome.yaml # Base package
      - esphome/nspanel_esphome_addon_display_light.yaml
      - esphome/nspanel_esphome_addon_climate_backup.yaml
      - esphome/nspanel_esphome_addon_climate_dual.yaml
      - esphome/nspanel_esphome_addon_espectre.yaml
```

Image size: 1413351 bytes, RAM: 40.5%, Flash: 77.0%

### ESPectre with Bluetooth Proxy and Climate Backup

```yaml
substitutions:
  wakeup_with_button_press: true
  backup_heater_relay: "1"
  backup_cooler_relay: "0"
  climate_backup_delay: "3"
esp32:
  framework:
    type: esp-idf
    sdkconfig_options:
      CONFIG_ESP_COEX_SW_COEXIST_ENABLE: n
      # With Wi-Fi enabled, software_coexistence: false only stops ESPHome from requesting software coexistence, and
      # ESP-IDF still enables it by default when Wi-Fi and Bluetooth are both in use, so this sdkconfig option is needed.
esp32_ble_tracker:
  software_coexistence: false
  scan_parameters:
    interval: 100ms
    window: 5ms
packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    files:
      - nspanel_esphome.yaml # Base package
      - esphome/nspanel_esphome_addon_display_light.yaml
      - esphome/nspanel_esphome_addon_climate_backup.yaml
      - esphome/nspanel_esphome_addon_climate_heat.yaml
      - esphome/nspanel_esphome_addon_espectre.yaml
      - esphome/nspanel_esphome_addon_bluetooth_proxy.yaml
```

Image size: 1813615 bytes, RAM: 77.2%, Flash: 98.8%
