# Customization

Table of contents:

- [Description](#description)
- [Instructions](#instructions)
- [Memory Management](#memory-management)
- [Removing Standard Settings](#removing-standard-settings)
- [Examples](#examples)
  - [API encryption](#api-encryption)
  - [Custom OTA password](#custom-ota-password)
  - [OTA encryption](#ota-encryption)
  - [Web server](#web-server)
  - [SNTP (time) server](#sntp-time-server)
  - [Sensor for display awake vs sleeping](#sensor-for-display-awake-vs-sleeping)
  - [Deep sleep](#deep-sleep)
  - [Enforce time zone](#enforce-time-zone)
  - [Compiling ESPHome on lower powered machines](#compiling-esphome-on-lower-powered-machines)
  - [Sleep & Wake-up buttons](#sleep--wake-up-buttons)
  - [Wake-up with hardware buttons](#wake-up-with-hardware-buttons)
  - [Set display as a light](#set-display-as-a-light) - DEPRECATED
  - [Current brightness sensor](#current-brightness-sensor)
  - [Scheduled actions](#scheduled-actions)
    - [Scheduled relay](#scheduled-relay)
    - [Scheduled climate](#scheduled-climate)
  - [Frameworks](#frameworks)
    - [Framework `esp-idf` (RECOMMENDED)](#framework-esp-idf-recommended)
    - [Framework `arduino` (DEPRECATED)](#framework-arduino-deprecated)
  - [Updating the partition table over the air](#updating-the-partition-table-over-the-air)
  - [Logger via UART](#logger-via-uart)
  - [Climate custom presets](#climate-custom-presets)
  - [Push button / Momentary switch](#push-button--momentary-switch)
  - [Hardware button scripts (v4.3.30+)](#hardware-button-scripts-v4330)
  - [Hardware button double click](#hardware-button-double-click)
  - [Hardware button debounce](#hardware-button-debounce)
  - [Expose relay fallback switch](#expose-relay-fallback-switch)
  - [Relay Interlocking](#relay-interlocking)
  - [Relays as a changeover switch](#relays-as-a-changeover-switch)

&nbsp;
&nbsp;

## Description

This project adds many features to your NSPanel, and we are constantly adding new ones based on user feedback.
However, you might have specific cases that are not included in the current implementation or are uncommon for other users.

You can take advantage of [ESPHome Configuration Types](https://esphome.io/guides/configuration-types.html)
to add your custom functionality or even to customize an existing functionality with minimum effort,
and this document intends to clarify how to use this and give some examples of customization.

Please feel free to add your own customization to this document by submitting a PR.

***IMPORTANT:***

- *Use customization at your own risk. Custom/advanced systems won't be supported by this project's team.*
- *Please monitor the memory consumption when using customizations. Getting closer to the full memory can drive to errors in the system or prevent your system to support the future updates.*

&nbsp;

## Instructions

There's nothing particular for this project, so you can just use any of the [ESPHome Configuration Types](https://esphome.io/guides/configuration-types.html)
and only edit your local ESPHome yaml settings.

Most of the ESPHome components in this project contain an `Id`,
which can be used together with the `!extend` key to add or replace existing code.

You should add your customizations at the customization area or at the end of your ESPHome YAML, as in the example below:

```yaml
substitutions:
  # Settings - Editable values
  device_name: "YOUR_NSPANEL_NAME"
  friendly_name: "Your panel's friendly name"
  wifi_ssid: !secret wifi_ssid
  wifi_password: !secret wifi_password
  ota_password: ""  # Optional: set OTA password, or use ${wifi_password} for backward compatibility (see migration guide)
  language: en      # Language code - see docs/localization.md for all supported codes
  api_encryption_key: !secret api_encryption_key  # Encrypt the communication between ESPHome and Home Assistant

  # Add-on configuration (if needed)
  ## Upload TFT
  upload_tft_automatically: true

  ## Add-on climate
  # heater_relay: "1"  # Possible values: "1" or "2"

# Customization area
##### My customization - Start #####

# More detailed log (for troubleshooting only)
logger:
  level: VERBOSE

##### My customization - End #####

# Basic and optional configurations
packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    ref: latest
    refresh: 300s
    files:
      - nspanel_esphome.yaml # Basic package
      # Optional advanced and add-on configurations
      # - esphome/nspanel_esphome_addon_climate_cool.yaml
      # - esphome/nspanel_esphome_addon_climate_heat.yaml
      # - esphome/nspanel_esphome_addon_climate_dual.yaml
      # - esphome/nspanel_esphome_addon_cover.yaml
      # - esphome/nspanel_esphome_addon_display_light.yaml  # Show the display as a light in Home Assistant
      # - esphome/nspanel_esphome_addon_panel_lock.yaml  # Child lock controlled from Home Assistant
```

## Memory Management

When adding new components or code to your ESP32, it's important to be mindful of memory usage.
Your device has limited memory, and every addition uses some of this precious resource.

### Understanding Memory Usage

After compiling your firmware, you'll see a summary showing how much memory your firmware needs.
Here's what it might look like:

```log
Successfully created esp32 image.
Linking .pioenvs/office-workstation-panel/firmware.elf
RAM:   [=         ]  10.5% (used 34484 bytes from 327680 bytes)
Flash: [=======   ]  67.5% (used 1239253 bytes from 1835008 bytes)
Building .pioenvs/office-workstation-panel/firmware.bin
Creating esp32 image...
Successfully created esp32 image.
```

- **Static Memory**: This is the memory required to load your firmware.
Running your firmware requires additional memory.
- **Dynamic Memory**: This is the memory allocated while your firmware is running.
ESPHome checks if your static memory usage exceeds your device's limits to prevent installation issues, but it doesn't check dynamic memory usage.
**Aim to keep static RAM usage below 20% and static Flash usage below 75%** to ensure there's enough room for dynamic operations.

### Risks of Exceeding Memory Limits

Exceeding memory limits can lead to issues:

- **During Compilation**: ESPHome might prevent firmware installation if static memory is too high.
- **During Runtime**: Exceeding dynamic memory can cause unexpected restarts.
- **During Startup**: If your device runs out of memory at startup, it may not load the firmware, resulting in a black screen and an unresponsive device.
The solution is to use a serial cable to reflash your device with a lighter firmware.

### Tips for Managing Memory

- Be cautious when adding memory-intensive components like `bluetooth_proxy`.
- Compile your firmware with the option to download it before installation.
This lets you check static memory usage without risking wireless installation issues.
- If your configuration is close to the flash limit (e.g. with `bluetooth_proxy`), see [Reducing flash usage](#reducing-flash-usage).

## Removing Standard Settings

You can use customizations to remove certain default components or settings from this project.
This is useful for altering standard settings or freeing up memory for additional components.
Here's how you might remove some default settings:

```yaml
# Removes the OTA password
ota:
  - id: !extend ota_std
    password: !remove
```

> [!IMPORTANT]
> Be aware of the implications before removing components or settings.
> Some of them are crucial for allowing your panel to interact correctly with the blueprint or for enabling ESPHome to install the firmware Over The Air.
> Incorrect removals could render your panel unusable, potentially requiring a reflash via a serial cable.

## Examples

> [!NOTE]
> Network settings, such as Wi-Fi, manual IP, gateway, DNS server, and the reboot when the connection fails, are
> described in [Network](network.md).

### API encryption
>
> [!IMPORTANT]
> Changing the API encryption can break the connection to Home Assistant,
> requiring the device to be removed from integrations (**Settings** > **Devices & services** > **ESPHome**) and then re-added.

This is highly recommended when you are transfer sensitive information between your panel and Home Assistant,
as when you use your panel to enter the PIN for an Alarm Control Panel.

```yaml
substitutions:
  # Encrypt the communication between ESPHome and Home Assistant
  api_encryption_key: !secret api_encryption_key
```

Each panel should have its own key, so use a different secret name for each panel.
You can get a new randomly generated valid key from the [ESPHome Native API Component](https://esphome.io/components/api/#configuration-variables) page.

> [!NOTE]
> Configurations that set the key directly in an `api:` block in the customization area keep working.

### Custom OTA password

By default, the OTA password is blank.
A panel without a password accepts the next OTA update with or without a password, so you can set your password directly:

```yaml
substitutions:
  ota_password: !secret ota_password
```

To change an existing password, the panel must receive the current password for the next update and then start using the new one.
First, keep your current password in `ota_password` and add this code:

```yaml
# change OTA password, remove after flashing
esphome:
  on_boot:
    - priority: 601.0
      then:
        - lambda: |-
            id(ota_std).set_auth_password("New password");
```

After flashing the device, remove the `on_boot` code above and set `ota_password` to the new password.

If your configuration still has the `on_boot` code above with a blank `ota_password`, the panel expects the password set in that code, but the next OTA update sends the blank one and is rejected.
Remove the `on_boot` code and set `ota_password` to the password used in that code.

> [!NOTE]
> Prefer the [OTA encryption](#ota-encryption) instead of a password.
> The OTA password only authenticates the uploader, while the encryption also protects the firmware image in transit.
> When `ota_encryption` is enabled, `ota_password` is used only for the migration, and the `on_boot` code above cannot be used.

### OTA encryption

The OTA update can be encrypted with the same key used by the [API encryption](#api-encryption).
This keeps the firmware image confidential in transit, which includes your Wi-Fi password and API key, and also authenticates the uploader, so no OTA password is needed.
It requires the [API encryption](#api-encryption).

> [!IMPORTANT]
> Once a panel runs firmware with OTA encryption required, it refuses OTA updates without the API encryption key.
> If the key is lost, the panel can only be recovered with a serial flash.
> The encryption applies to the ESPHome OTA (`ota_std`) only, not to the HTTP OTA used by the prebuilt firmware to download its updates.

Enable it with the `ota_encryption` substitution:

```yaml
substitutions:
  api_encryption_key: !secret api_encryption_key
  ota_encryption: true
```

How to get there depends on how your panel is updated today:

- **New panel, flashed by serial:** add the code above before the first flash.
- **Panel with a blank `ota_password`:** the panel must already run a firmware that offers the encryption.
  Check the device log for `Encryption: offered, plaintext accepted`.
  If it is not there, add the API encryption if needed and install once with `ota_encryption: false`, then add `ota_encryption: true` and install again.
- **Panel with an OTA password:** add `ota_encryption: true` and keep your current `ota_password` for one install.
  The password is used only to send this update to the running firmware, and is not built into the new one.
  After that install, set `ota_password` back to blank (or remove it): ESPHome warns about it on every upload until then.
  If your configuration sets the password directly in `ota_std` (`- id: !extend ota_std` with `password:`), move it to `ota_password` for this install and remove that override,
  otherwise ESPHome rejects the password next to the required encryption.

After the migration, the device log should show `Encryption: required`.
For more details, see ESPHome's [Enabling Encryption on an Existing Device](https://esphome.io/components/ota/esphome/#enabling-encryption-on-an-existing-device) guide.

> [!NOTE]
> Previous versions of this guide enabled the OTA encryption by extending `ota_std` with `password: !remove` and `encryption:`.
> That configuration keeps working, but you can replace it with `ota_encryption: true`.

### Web server

The web server is not included by default. To add it, protected with your own credentials:

```yaml
# Add the web server with custom credentials
web_server:
  auth:
    username: !secret web_server_username
    password: !secret web_server_password
```

The web server uses a significant amount of memory, so check the [memory usage](#memory-management) after adding it.

### Feedback when Home Assistant is unavailable

While Home Assistant is disconnected, the panel does not open pages that need it:

- On the home page, the Wi-Fi icon blinks to point at the cause.
- On any other page that needs Home Assistant, the panel returns to the home page.
- When waking up, the panel opens the home page if the selected **Wake-up page** needs Home Assistant.

The pages that work without Home Assistant are the home page, settings, QR code, and the climate page when it shows the embedded thermostat.

After a restart without Home Assistant, the panel waits about a minute for it and then completes its boot on its own, with the settings it has stored.
Once Home Assistant is connected, it asks the Blueprint for its settings again, within about 90 seconds.

You can also play a tone when this happens. It is disabled by default:

```yaml
substitutions:
  # Play a tone when something requiring Home Assistant is used while it is disconnected
  page_unavailable_sound: true
  # Optional: replace the default tone (RTTTL)
  tone_page_unavailable: "unavailable:d=16,o=5,b=160:a5,e5"
```

#### Showing a status in a home page value

A customization can use one of the home page values to show a status while Home Assistant is disconnected,
and give the value back when it returns. This example uses the fourth value (`value04`):

```yaml
script:
  # Runs when Home Assistant connects or disconnects, and on every watchdog round
  - id: !extend update_flag_api_ready
    then:
      - lambda: |-
          static bool status_shown = false;
          const bool connected = api_server->is_connected_with_state_subscription();
          if (!connected and !status_shown) {
            status_shown = true;
            disp1->set_component_text("home.value04_icon", Icons::MDI_HOME_ALERT);
            disp1->set_component_text("home.value04", "Offline");
            // Shown on the home page now, or when it opens
            home_vis_set("value04", true);
            if (is_home_page()) {
              disp1->set_component_visibility("value04", true);
              disp1->set_component_visibility("value04_icon", true);
            }  // if (is_home_page())
          } else if (connected and status_shown) {
            status_shown = false;
            // Draws the value again from its entity; a value with no entity selected is hidden again
            if (!home_value_redraw(3)) {  // 0 is value01, 3 is value04
              home_vis_set("value04", false);
              if (is_home_page()) {
                disp1->set_component_visibility("value04", false);
                disp1->set_component_visibility("value04_icon", false);
              }  // if (is_home_page())
            }  // if (!home_value_redraw(3))
          }  // if (connected)
```

When the value has an entity selected in the Blueprint, `home_value_redraw()` brings back its text, icon and colours
from what the panel last received, without waiting for Home Assistant to send them again.

### SNTP (time) server

By default, the panel takes its time from Home Assistant.
Until it has a time, for example after a power loss while Home Assistant is unavailable, the panel shows `--:--` instead of the time, and no date.
You can add Network Time (SNTP) servers as a second time source with the `sntp_servers` substitution (up to 3, separated by `;`).

Network Time servers only need Wi-Fi, so after a power loss, when the panel has no time, they bring it back without waiting for Home Assistant:

- The clock is shown as soon as the panel is on the network, also while Home Assistant is still starting or unavailable.
- Time-based customizations, such as scheduled relays with `on_time`, work without Home Assistant.

Until Home Assistant connects, this time is shown in the timezone detected when the firmware was built.
If that differs from your timezone (for example, when the firmware is built on another computer), set it as described in [Enforce time zone](#enforce-time-zone).

```yaml
substitutions:
  # Router as Network Time server, with public NTP Pool servers as fallback
  sntp_servers: "192.168.0.1;0.pool.ntp.org;1.pool.ntp.org"
```

Prefer a Network Time server in your network, as many routers provide one, so the time requests stay local.
Public servers, such as the [NTP Pool](https://www.ntppool.org/), are on the internet: see [Network](network.md#internet-access) for what is exchanged and the firewall rules.

> [!IMPORTANT]
> If you previously changed `time_provider` to `platform: sntp`, that customization keeps working, but the panel no longer takes its time from Home Assistant.
> Prefer removing it and setting `sntp_servers` instead. Do not use both, as ESPHome supports only one SNTP time source and the build fails.

### Sensor for display awake vs sleeping

Creates a binary sensor to indicate either when the display is showing some page (`on`) or sleeping (`off`).

```yaml
# Is display awake?
binary_sensor:
  - name: Display state
    id: display_state
    platform: template
    lambda: |-
      return (current_page_id != get_page_id("screensaver"));
```

You can easily invert the meaning to have a sensor for display sleeping:

```yaml
# Is display sleeping?
binary_sensor:
  - name: Display sleeping
    id: display_sleeping
    platform: template
    lambda: |-
      return (current_page_id == get_page_id("screensaver"));
```

### Deep sleep

In this example, the panel will deep sleep for 7 hours, starting at 23:00:00 every day, for its maximum energy saving.

During this time, nothing will be shown, the screen will be off and therefore no response to touch, and the panel will be disconnected from Wi-Fi,
but you can still wake-up the panel by pressing one of the hardware buttons (the left one in this example):

```yaml
# Define the wake-up button. Use pin 14 for left button or pin 27 for right button
deep_sleep:
  wakeup_pin:
    number: 14
    allow_other_uses: true
  wakeup_pin_mode: INVERT_WAKEUP

binary_sensor:
  - id: !extend left_button
    pin:
      allow_other_uses: true

time:
  - id: !extend time_provider
    on_time:
      - hours: 23
        minutes: 0
        seconds: 0
        then:
          - deep_sleep.enter:
              sleep_duration: 7h
```

You can find more ideas around this on [Blackymas/NSPanel_HA_Blueprint#955](https://github.com/Blackymas/NSPanel_HA_Blueprint/issues/955).

### Enforce time zone

If your system is not showing the time in the correct timezone,
it's probably ESPHome not succeeding on finding your time zone.
You can easily force a timezone by adding this to your ESPHome settings:

```yaml
time:
  - id: !extend time_provider
    timezone: "America/Cancun"
```

For more information on how to set the timezone in ESPHome,
please refer to the official documentation for the [ESPHome Time component configuration](https://esphome.io/components/time/#configuration-variables).

### Compiling ESPHome on lower powered machines

For systems with lower CPU or memory capabilities, like an RPi 3 or systems with less than 2GB of RAM,
this could help preventing errors caused by lack of resources when compiling ESPHome firmware.

More details on the [ESPHome docs](https://esphome.io/changelog/2022.11.0.html#running-esphome-on-lower-powered-machines).

```yaml
# Limit the amount of resources used for compiling
esphome:
  compile_process_limit: 1
```

### Sleep & Wake-up buttons

There are several ways to wake-up or put your panel to sleep, but in this example we tried a simple approach by adding two buttons (you can implement only one of those if you want):

```yaml
button:
  # Adds a button to put the panel to sleep
  - name: Sleep
    id: force_sleep
    platform: template
    icon: mdi:sleep
    on_press:
      then:
        - logger.log: Button Sleep pressed
        - script.execute: go_sleep
  
  # Adds a button to wake-up the panel (similar to the existing action)
  - name: Wake-up
    id: force_wake_up
    platform: template
    icon: mdi:alarm
    on_press:
      then:
        - logger.log: Button Wake-up pressed
        - script.execute:
            id: wakeup
            reset_timer: true
```

### Wake-up with hardware buttons

By default, pressing a hardware button while the display is sleeping only sends the button event to Home Assistant,
and the display remains on the screensaver. To also wake the display, add the following substitution:

```yaml
substitutions:
  wakeup_with_button_press: true  # Wake the display when a hardware button is pressed
```

When enabled, a short or long click on either hardware button while the display is sleeping wakes it on the page
selected in "Wake-up page" and resets the sleep, dimming and page timers, as a touch on the screen would.
The button event is still sent to Home Assistant as usual.

This runs locally on the panel, so it neither requires the `wake_up` API action nor a Home Assistant automation.

To wake the display at "Display Brightness Dimdown" instead of the regular "Display Brightness", also add:

```yaml
substitutions:
  wakeup_with_button_press: true         # Wake the display when a hardware button is pressed
  wakeup_with_button_press_dimmed: true  # ... at the dimmed brightness
```

With `wakeup_with_button_press_dimmed` enabled, the display is held at the dimmed brightness after a hardware button
wake-up, including on page changes. Further hardware button presses on a dimmed display only reset the timers, without
raising the brightness. A touch on the screen restores the regular brightness, and the hold is released when the display
goes back to sleep.

Without this option, the regular "Display Brightness" only returns on an action of yours: a touch on the screen, a hardware button,
a wake-up asked by a sensor or through the `wake_up` action, or a page opened by Home Assistant (such as a notification).
What the panel does on its own keeps a dimmed display at "Display Brightness Dimdown":
the return to the home page after the page timeout, and the wake-up page shown after a restart, also after a power outage in the middle of the night.

### Set display as a light

> [!NOTE]
> This functionality is now available as an official [Add-on Display Light](addon_display_light.md).
> If you have this added as a customization, please remove it and use the add-on instead for official support and updates.

### Current brightness sensor

Exposes to Home Assistant the current brightness of your panel.

```yaml
sensor:
  - id: current_brightness  # Display Brightness - Current value (%)
    name: Display Current brightness
    platform: nextion
    variable_name: dim
    precision: 0
    accuracy_decimals: 0
    unit_of_measurement: "%"
    icon: mdi:brightness-percent
    internal: false
    disabled_by_default: false
```

### Scheduled actions

Although ESPHome doesn't have a Scheduler component, it is possible to use the timer to schedule actions and this is entirely managed in the device,
so it will work even if Home Assistant and/or the Wi-Fi are unavailable.

Following some examples:

#### Scheduled relay

```yaml
# Scheduled relay
time:
  - id: !extend time_provider
    on_time:
      - hours: 7
        minutes: 30
        seconds: 0
        then:
          - switch.turn_on: relay_1
      - hours: 12
        minutes: 15
        seconds: 0
        then:
          - switch.turn_off: relay_1
      - hours: 19
        minutes: 0
        seconds: 0
        then:
          - switch.turn_on: relay_1
      - hours: 23
        minutes: 30
        seconds: 0
        then:
          - switch.turn_off: relay_1
```

#### Scheduled climate
>
> [!NOTE]
> This requires add-on climate to be installed

```yaml
# Scheduled climate
time:
  - id: !extend time_provider
    on_time:
      - hours: 7
        minutes: 0
        seconds: 0
        then:
          - climate.control:
              id: thermostat_embedded
              mode: auto
              target_temperature: 22°C
      - hours: 19
        minutes: 0
        seconds: 0
        then:
          - climate.control:
              id: thermostat_embedded
              mode: auto
              target_temperature: 20°C
      - hours: 23
        minutes: 0
        seconds: 0
        then:
          - climate.control:
              id: thermostat_embedded
              mode: auto
              target_temperature: 18°C
```

### Reducing flash usage

Configurations with memory-intensive add-ons, such as the [Bluetooth Proxy](addon_bluetooth_proxy.md), can get close to the flash limit.
Setting the ESP32 assertion level to `SILENT` saves about 55 kB of flash:

```yaml
esp32:
  framework:
    advanced:
      # Failed assertions still abort and reboot the panel, but without the file/line/expression strings
      assertion_level: SILENT
```

> [!NOTE]
> A failed assertion still reboots the panel, but the crash log no longer shows the `assert failed:` line with the file, line and expression that failed.
> This makes crashes harder to troubleshoot, so when reporting a crash, remove this setting first if you can reproduce it.
>
> Do not use `assertion_level: DISABLE`, as it lets the firmware continue running after a failed assertion.

### Frameworks
<!-- markdownlint-disable MD028 -->
> [!WARNING]
> **Arduino framework support has been deprecated as of v4.3.22**. While existing configurations may continue to work,
> Arduino framework is no longer officially supported or tested. New users should use ESP-IDF framework only.

> [!IMPORTANT]
> When switching between frameworks, make sure to update the device with a serial cable as the partition table is different between the two frameworks
> as [OTA Update Component](https://esphome.io/components/ota) updates will not change the partition table,
> unless it is updated separately (see [Updating the partition table over the air](#updating-the-partition-table-over-the-air)).
> While it will appear to work, the device will boot the old framework after a reset.
<!-- markdownlint-enable MD028 -->

If you have absolute need to change framework via OTA, please ensure you flash your device twice in a row
to increase the chances to have both partitions with the new firmware.

This project currently uses `esp-idf` as default framework.
You can overlap the settings with this customization.

> [!NOTE]
> For more info about frameworks, please visit [ESPHome docs](https://esphome.io/components/esp32).

`esp-idf` is maintained by EspressIF and is kept updated,
more boards are supported and the memory management is better,
making it ideal if you want to customize your panel to support memory consumption functionalities,
like `bluetooth_proxy` or [Improv](https://www.improv-wifi.com/).
Consequently, this project uses `esp-idf` as the default framework since `v4.3.0`.

~~However, the `arduino` protocol still very popular and, therefore, more components are available and the project allows to switch between the frameworks
by adding the following lines in your panel's yaml file.~~

#### Framework `esp-idf` (RECOMMENDED)

```yaml
# Change framework to esp-idf - should not be required as this is the default
esp32:
  framework:
    type: esp-idf
```

#### Framework `arduino` (DEPRECATED)

> [!WARNING]
> **DEPRECATED:** Arduino framework support is no longer maintained or tested. Migration to ESP-IDF is strongly recommended.

```yaml
# Change framework to arduino - NOT RECOMMENDED
esp32:
  framework:
    type: arduino
```

### Updating the partition table over the air

Panels first installed with much older firmware, or with other firmware such as Tasmota, can have
an old partition table with a small NVS partition (20 KB instead of 448 KB).
A regular update over the air never changes the partition table, but since ESPHome 2026.5
it can be updated over the air in a separate step, without opening the panel.

<!-- markdownlint-disable MD028 -->
> [!CAUTION]
> Keep the panel powered for the whole update (usually under 15 seconds).
> If the power is cut or the panel restarts while the table is written, the panel can only be recovered over USB.

> [!IMPORTANT]
> The NVS partition moves, so **everything stored on the panel is erased**: the temperature calibration,
> the settings changed from Home Assistant (such as brightness and timeouts), and the last state of the relays.
> Take note of your settings first. The Blueprint sends the entities and pages again after the restart.
> The Wi-Fi credentials come from your YAML and are not affected, unless you customized the panel
> to set them through a fallback hotspot.
<!-- markdownlint-enable MD028 -->

1. Allow the partition update in your panel's YAML, then install that firmware as usual:

   ```yaml
   ota:
     - id: !extend ota_std
       allow_partition_access: true
   ```

2. Upload the partition table from the ESPHome command line, with the same YAML
   (the table comes from the last compilation, so compile first):

   ```bash
   esphome compile your-panel.yaml
   esphome upload --partition-table your-panel.yaml
   ```

   The panel checks the new table before writing anything. When it is not compatible with the firmware
   that is running, it refuses it and logs why, and nothing in the flash is changed.
   After the update, the panel restarts with the new table.

3. Remove `allow_partition_access` from the YAML and install the firmware again.
   This also writes the firmware to the second app partition.

For more details, see [Partition Table Update](https://esphome.io/components/ota/esphome/) in the ESPHome documentation.

#### Running the commands with the ESPHome add-on in Home Assistant

The ESPHome Device Builder has no button for these commands, but they can be run inside the add-on.
With a terminal app that can reach the add-on's container, such as **Advanced SSH & Web Terminal**
(with its protection mode disabled), open a shell in the ESPHome container, in the folder with your YAML files:

```bash
docker exec -it -w /config/esphome $(docker ps -q -f name=esphome) bash
```

Then run the commands from step 2 there.

#### Updating the bootloader (optional)

With `allow_partition_access` still enabled, the bootloader can be updated the same way, after the partition table:

```bash
esphome upload --bootloader your-panel.yaml
```

It is not needed for the partition table, but a current bootloader allows
`sram1_as_iram`, which gives 40 KB more IRAM for heavy customizations:

<!-- markdownlint-disable MD028 -->
```yaml
esp32:
  framework:
    advanced:
      sram1_as_iram: true
```

> [!CAUTION]
> If the power is cut while the bootloader is written, the panel does not start anymore
> and can only be recovered over USB.

> [!WARNING]
> Enable `sram1_as_iram` only on panels with a bootloader from ESP-IDF 5.1 or later
> (ESPHome logs `Bootloader supports SRAM1 as IRAM` at boot when it is).
> With an older bootloader, the panel does not start after the update and can only be recovered over USB.
> For this reason, it is not enabled by default.
<!-- markdownlint-enable MD028 -->

### Logger via UART

By default, the logging via hardware UART is enabled in this project since v4.3.22.

### Climate custom presets

```yaml
# Add custom presets to your climate (heat in this example)
climate:
  - id: !extend thermostat_embedded
    default_preset: "Home"
    preset:
      - name: "Off"
        default_target_temperature_low: ${temp_min} ${temp_units}
        mode: "off"
      - name: Home
        default_target_temperature_low: 21 ${temp_units}
        mode: "heat"
      - name: Away
        default_target_temperature_low: 16.5 ${temp_units}
        mode: "heat"
      - name: Sleep
        default_target_temperature_low: 17.5 ${temp_units}
        mode: "heat"
```

### Push button / Momentary switch

You can set the physical relays to be `on` only while the hardware buttons are pressed, and then back to `off` when the buttons are released:

```yaml
binary_sensor:
  # Left button custom action: Push button / Momentary switch - Relay 1
  - id: !extend left_button
    on_click:
      then:
    on_press:
      then:
        - switch.turn_on: relay_1
    on_release:
      then:
        - switch.turn_off: relay_1

  # Right button custom action: Push button / Momentary switch - Relay 2
  - id: !extend right_button
    on_click:
      then:
    on_press:
      then:
        - switch.turn_on: relay_2
    on_release:
      then:
        - switch.turn_off: relay_2
```

### Hardware button scripts (v4.3.30+)

Starting from version 4.3.30, the project provides dedicated scripts for hardware button events that can be extended with custom actions.
This approach is more efficient than using the generic `ha_button` service and reduces unnecessary load on your ESP32.

The available scripts are:

- `button_left_press_long` - Triggered when the left button is pressed and held
- `button_left_press_short` - Triggered when the left button is pressed briefly
- `button_left_press_double` - Triggered when the left button is clicked twice
- `button_left_release` - Triggered when the left button is released
- `button_right_press_long` - Triggered when the right button is pressed and held
- `button_right_press_short` - Triggered when the right button is pressed briefly
- `button_right_press_double` - Triggered when the right button is clicked twice
- `button_right_release` - Triggered when the right button is released

These scripts are particularly useful when you need custom behavior during network disconnections or want to implement local fallback functionality.

#### Example: HTTP requests when Home Assistant is disconnected

This example shows how to control external devices via HTTP requests when your NSPanel loses connection to Home Assistant,
such as controlling a Shelly device directly:

```yaml
# Ensure the http_request component is available
http_request:

script:
  # Left button long press - Open roller shutter
  - id: !extend button_left_press_long
    then:
      - if:
          condition:
            - not:
                api.connected:  # Only execute when Home Assistant is disconnected
          then:
            - http_request.get:
                url: http://192.168.1.100/roller/0?go=open

  # Left button release - Stop roller shutter
  - id: !extend button_left_release
    then:
      - if:
          condition:
            - not:
                api.connected:  # Only execute when Home Assistant is disconnected
          then:
            - http_request.get:
                url: http://192.168.1.100/roller/0?go=stop

  # Right button long press - Close roller shutter
  - id: !extend button_right_press_long
    then:
      - if:
          condition:
            - not:
                api.connected:  # Only execute when Home Assistant is disconnected
          then:
            - http_request.get:
                url: http://192.168.1.100/roller/0?go=close

  # Right button release - Stop roller shutter
  - id: !extend button_right_release
    then:
      - if:
          condition:
            - not:
                api.connected:  # Only execute when Home Assistant is disconnected
          then:
            - http_request.get:
                url: http://192.168.1.100/roller/0?go=stop
```

#### Example: Custom logging and actions

```yaml
script:
  # Custom short press action for left button
  - id: !extend button_left_press_short
    then:
      - logger.log: "Left button short press detected"
      - lambda: |-
          ESP_LOGI("button", "Custom left button short press action");
          // Add your custom C++ code here

  # Custom long press action for right button with delay
  - id: !extend button_right_press_long
    then:
      - logger.log: "Right button long press detected"
      - delay: 1s
      - switch.toggle: relay_2  # Toggle relay after 1 second delay
```

> [!TIP]
> Using these dedicated scripts instead of the `ha_button` service reduces CPU load and provides more precise control over button behavior.
> The `api.connected` condition ensures that custom actions only execute when Home Assistant is unavailable, allowing normal operation to resume once connectivity is restored.

### Hardware button double click

Each hardware button can report a double click as its own event, next to the single click and the hold:

| Pattern | `command` of the `button_click` event | When it is sent |
| --- | --- | --- |
| Single click | `short_click` | one press, released before another press starts |
| Double click | `double_click` | two presses in a row |
| Hold | `long_click` | while the button is held, at 0.8 s |

The Blueprint exposes one action per pattern and button ("custom action", "double click action" and "custom hold action"),
so nothing has to be coded for this. On the panel, `button_left_press_double` and `button_right_press_double` run for the
double click, like the other button scripts.

#### Enabling it

The double click is opt-in, per button. Without the option, the buttons keep their current behaviour: the single click
is dispatched at release, without any additional delay.

```yaml
substitutions:
  hw_button_left_double_click: true  # Double click on the left button
```

`hw_button_right_double_click: true` does the same for the right button. Both can be set together.

**The cost of the option:** with it enabled, every single click on that button is delayed by `multi_click_gap`
(0.35 s by default), because the panel waits for a possible second press. The local relay toggle
(`button_left_press_short`, `button_right_press_short`) and the screensaver wake-up move by the same amount.
A click followed quickly by a hold is reported as a hold only, so the first click is lost in that case.

#### Timing

A press counts as one click while it lasts up to `multi_click_press`, and a second press has to follow within
`multi_click_gap` to make it a double click. Both are substitutions when the default timing doesn't suit you:

```yaml
substitutions:
  multi_click_press: 500ms  # Longest press still counted as a click
  multi_click_gap: 300ms    # Time allowed between the two presses
```

Both patterns end with the same `multi_click_gap` window, and that is what keeps a double click from also being
reported as a single click.

`multi_click_press` has to stay below the 0.8 s hold threshold. The hold pattern is evaluated first, so a longer
value would report every press in that range as a hold instead of a click.

A press that lasts longer than `multi_click_press` but is released before the hold threshold is still reported as a
single click, so no press is lost.

Two presses in a row where one of them is released between `multi_click_press` and the hold threshold, in either
order, are reported as two single clicks, which is what the panel does without the option as well.

### Hardware button debounce

By default, the hardware buttons react to any press, however short. If a button acts by itself, or one press is
reported as two, set a debounce time to ignore signals shorter than that:

```yaml
substitutions:
  hw_button_debounce: 50ms
```

It applies to both buttons, and to everything they do: the clicks, the hold, the local relay control and the
screensaver wake-up. Each press and release is reported that much later, so keep the value small: 20 ms to 100 ms
is not noticeable in use, while a longer time starts to ignore quick taps.

A button with the [double click](#hardware-button-double-click) enabled already has a debounce of 20 ms, which this
value replaces.

### Expose Relay Fallback Switch

You can configure a local fallback relay to integrate with Home Assistant.
This is particularly useful for devices like WiFi-connected lights.
For instance, you can program it to cut the power to a connected light under certain conditions, directly via a switch.

#### Use Case

One application, as utilized by @tikismoke and detailed in
[Blackymas/NSPanel_HA_Blueprint#1349](https://github.com/Blackymas/NSPanel_HA_Blueprint/issues/1349),
is in response to fluctuating energy prices.
When the energy price is high, an automation can change the fallback mode to cut off the relay.
This ensures that the bulb does not consume energy in standby mode. However, it will still function normally with `light.toggle` from the blueprint in all other cases.
Local control is reinstated when the power price returns to normal.
On the next switch activation, the relay turns `on`, powering up the bulb.
Subsequent activations will trigger `light.toggle` from the blueprint, as this functionality is already embedded in the ESPHome YAML code.

> [!NOTE]  
> In this scenario, the bulb must be set to turn `on` automatically when power is restored.

```yaml
switch:
  # Expose relay local control switch to Home Assistant
  - name: Relay 1 Local
    platform: template
    id: relay1_local
    entity_category: config
    internal: false
    optimistic: true
    lambda: |-
      return static_cast<bool>(id(hardware_settings).relay1_local);
    on_state:
      then:
        - lambda: |-
            id(hardware_settings).relay1_local = x;
            ESP_LOGI("custom", "Relay 1 Local turned %s", ONOFF(x));
  - name: Relay 2 Local
    platform: template
    id: relay2_local
    entity_category: config
    internal: false
    optimistic: true
    lambda: |-
      return static_cast<bool>(id(hardware_settings).relay2_local);
    on_state:
      then:
        - lambda: |-
            id(hardware_settings).relay2_local = x;
            ESP_LOGI("custom", "Relay 2 Local turned %s", ONOFF(x));
```

### Relay Interlocking

This is using ESPHome capability to prevents the two relays to be active at the same time, which could be useful in some cases,
like to control a cover like discussed in
[Blackymas/NSPanel_HA_Blueprint#965](https://github.com/Blackymas/NSPanel_HA_Blueprint/issues/965).

> [!WARNING]
> There are some considerations about using software interlocking on the [ESPHome GPIO Switch documentation](https://esphome.io/components/switch/gpio.html#interlocking).
> Please read that carefully to understand what this is doing.

```yaml
switch:
  # Prevents the two relays to be on simultaneously
  - id: !extend relay_1
    interlock: [relay_1, relay_2]
    interlock_wait_time: 500ms  # Please adjust this accordingly
  - id: !extend relay_2
    interlock: [relay_1, relay_2]
    interlock_wait_time: 500ms  # Please adjust this accordingly
```

### Relays as a changeover switch

This turns the two relays into a single changeover (SPDT) switch, as used in lighting circuits controlled from two places,
known as "two-way" switching in the UK, "3-way" in North America and Brazil, and "staircase" switching in some other countries.
With this, the panel can replace the switch wired to the supply line, and the light can still be switched at both ends without Wi-Fi or Home Assistant,
as discussed in [#862](https://github.com/edwardtfn/NSPanel-Easy/issues/862).

The relays are always kept in opposite states: when one relay turns on, the other turns off, and the other way around.
This works with any change of the relays, from the hardware buttons, the display, Home Assistant or automations.
As a result, only one hardware button needs to be assigned to a relay, and the other button is free for other uses.

```yaml
switch:
  # Changeover switch: relay 2 is always in the opposite state of relay 1
  - id: !extend relay_1
    on_state:
      then:
        - lambda: |-
            relay_2->control(not x);
            global_preferences->sync();  // Store the relay states now, instead of waiting for the next flash write

  # Changeover switch: relay 1 is always in the opposite state of relay 2
  - id: !extend relay_2
    on_state:
      then:
        - lambda: |-
            relay_1->control(not x);
            global_preferences->sync();  // Store the relay states now, instead of waiting for the next flash write
```

Notes:

- For the hardware buttons to work without Home Assistant, set the relays to local control in the Blueprint,
  or to fallback mode if Home Assistant should handle them while it is connected.
- The relay states are restored after a restart or a power loss. If both relays are in the same state, for example after flashing this customization,
  the next change of either relay brings them back to opposite states.
- `global_preferences->sync()` writes the relay states to flash as soon as they change, instead of at the regular interval (60 seconds by default),
  so the last state is restored even after a power loss right after a change.
  Each change of the relays writes to flash once, which is negligible for a light switch used a few times a day,
  but this is not recommended for relays switched many times per minute, as it wears the flash memory.
- Both relays may be in the same state for a fraction of a second while switching. This is harmless in a lighting circuit.

> [!WARNING]
> This changes how the relays behave, but not how they are wired.
> Please make sure the wiring is right for your installation, and have it done by a qualified electrician where required.
>
> Do not use this with the [cover add-on](addon_cover.md) or any other use of the relays that needs both of them off at the same time:
> the cover add-on stops the motor by turning both relays off, and with this customization, turning one relay off turns the other one on,
> so the motor could keep running.

### Restart with 15s button press

This could be used to have an easy way to restart your panel locally in addition to the [reset pin in the bottom of your panel](pics/eu_reset_button.png).

```yaml
binary_sensor:
  # Restarts the Nextion display after pressing and holding the left button for 15s
  - id: !extend left_button
    on_multi_click:
      - timing:
          - ON for at least 15.0s
        invalid_cooldown: ${invalid_cooldown}
        then:  # Restart the display
          - switch.turn_off: screen_power
          - delay: 5s
          - switch.turn_on: screen_power
          - delay: 2s
          - lambda: disp1->soft_reset();

  # Restarts ESPHome after pressing and holding the right button for 15s
  - id: !extend right_button
    on_multi_click:
      - timing:
          - ON for at least 15.0s
        invalid_cooldown: ${invalid_cooldown}
        then:  # Restart the panel
          - button.press: restart_nspanel
```
