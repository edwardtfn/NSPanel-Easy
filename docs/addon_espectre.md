# Add-on: ESPectre motion detection

## Description

This add-on enables the use of your panel's Wi-Fi traffic to act as a motion sensor using the
ESPectre component built into ESPHome. See [ESPectre.dev](https://espectre.dev) for details on how the module works and for its license conditions.

If the display is blank, and motion is detected, the display wakes up.

For best results you will need to make adjustments in _Home Assistant > Settings > Devices > ESPHome_ for each panel and calibrate with no-one in the room.

### Attention

1. The NSPanel is capable of running this add-on in addition to everything else it is doing.
   Be kind to it and keep an eye on the image size when building. If you have too many add-ons, you might need to choose.
   It is particularly demanding to use Bluetooth at the same time as Wi-Fi motion detection, as they share the same radio and airtime.
   The tweaks documented below make some necessary compromises to allow both to work together, but the combination is not recommended.
2. This add-on repurposes the status icon (chip) normally used for **relay 2**: it shows motion instead of the relay state.
   The relay itself keeps working, but its state is no longer shown on the display.
   Consider this before combining it with add-ons that use relay 2, such as [Cover](addon_cover.md) or climate backup relay on relay 2 [Climate](addon_climate.md).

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
<!-- markdownlint-enable MD013 MD033 -->

`espectre_ref` and `espectre_direct_api` are no longer used, and can be removed from your settings.

## Entities

| Entity | Type | Description |
| :- | :- | :- |
| ESPectre Motion | Binary sensor | Motion detected. Wakes up the display and shows the relay 2 chip. |
| Calibration Active | Binary sensor | On while ESPectre calibrates. |
| Movement Score | Sensor | The current movement level. |
| Motion Threshold, Motion On Hits, Motion Off Hits | Number | Detection tuning. |
| CSI Traffic Source, Detection Profile, CSI Packet Spacing | Select | Traffic and detection settings. |
| Sensing Enabled | Switch | Turns the detection on or off. Kept over restarts. |
| Recalibrate | Button | Starts a new calibration. Leave the room empty while it runs. |
| Generator Rate, Traffic TX/RX Rate, CSI Accepted Rate, CSI Temporal Occupancy, WiFi RSSI | Sensor (diagnostic) | Traffic diagnostics. |
| Refresh Diagnostics | Button (diagnostic) | Updates the diagnostic sensors. |

Sensing stops during OTA and TFT uploads. Both end with a restart, after which sensing resumes when "Sensing Enabled" is on.
A failed or aborted OTA does not restart the panel by itself, so the panel restarts to bring ESPectre back.

## Blueprint settings

In General Settings make sure that `relay 2` has a visible colour and icon - `cyan` and `mdi:motion-sensor` for example.

## ESPectre Manager app for Home Assistant

Head over to [ESPectre.dev](https://espectre.dev) for details.
Getting the balance right between traffic modes may take a bit of work.

### When to use external traffic

By default, each panel makes its own traffic (`wifi_raw`): it sends packets to your access point and measures the replies, about 100 packets per second.
With a few panels on the same access point, that works fine.
Each added panel adds its own stream, though, so with more panels on one access point, the traffic adds up.

ESPectre gives no fixed number of devices for this, as it depends on your access point and on how busy your Wi-Fi already is.
Consider external traffic when one of these happens:

- The **CSI Accepted Rate** of a panel stays well below about 100 packets per second, or its **Traffic TX/RX Rate** drops, after another ESPectre device is added.
- Motion detection gets less reliable as you add devices, or other Wi-Fi devices slow down.
- Several ESPectre devices share one access point, and you would rather have one shared stream than one per device.

In external mode, a panel sends nothing and measures the traffic from another host.
The ESPectre app for Home Assistant ([ESPectre Traffic Generator](https://espectre.dev/guides/home-assistant/)) sends one stream that several sensors share,
and its sidebar panel switches each device between its own traffic and the external stream at run time.
Since ESPectre 3.1, multicast ping is the recommended external source.
If multicast does not reach your panels, send to each panel's IP address instead, and reserve those addresses in your router.

To start a panel in external mode, set `espectre_traffic_generator_mode: "external"` in your substitutions.
Properly configured, there is no problem using a dozen or more panels in combination with the traffic generator app.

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
  backup_cooler_relay: "0"  # Relay 2 status icon is used by ESPectre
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
  backup_cooler_relay: "0"  # Relay 2 status icon is used by ESPectre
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
