# Blueprint Automation

This article covers the settings in the Blueprint Automation.

The Blueprint Automation is the central configuration element of this solution for the NSPanel.

In principle, the setup of the automation is self-explanatory.
The individual elements of the Blueprint are described below.

It is possible to change both the color of the labels and the icons for most of the elements on each screen.

On the blueprint settings, you will be able to select any of the MDI icons supported by Home Assistant,
however, your panel will only support the icons available on the
[NSPanel-Easy Material Design Icons](https://edwardtfn.github.io/NSPanel-Easy/icons/cheatsheet.html).

For an easier overview, the menu items "Icon Color" and "Label Color" will not be described separately in the following documentation.

To keep the list short, the settings of a chip, a custom button of the home page, a climate page button or a button of the button pages
(its icon, name, colors, ...) appear only after its entity is selected. Clearing the entity hides them again, and they have no effect while hidden.
The hold custom action of a climate page button stays visible, as it runs on a long press whatever the entity.
The settings of the home page values, the climate, water heater and humidifier values and the entities pages stay visible,
as their entities are also used to follow their changes; only the graph limits of a home page value appear when its graph is enabled.

## Basic settings

### NSPanel device (REQUIRED)

You will be presented with a list of all of your ESPHome ESP32 devices and you must select your panel from the list.

This is technically the only required field, as basic functionality will be available when the Blueprint knows to which panel it has to send the settings.

> [!NOTE]
> You cannot have more than one blueprint-based automation per each panel

### Language for NSPanel

Language is no longer configured in the Blueprint. It is now set directly in your ESPHome YAML
as a substitution, which means only your chosen language's strings are compiled into the firmware —
saving memory and allowing the panel to display correct date and UI strings even when offline.

To set your language, add the `language` substitution to your ESPHome YAML:

```yaml
substitutions:
  language: pt  # Portuguese - see docs/localization.md for all supported codes
```

For the full list of supported language codes, see [Localization](localization.md).

### Date format

Select how you want to see the date displayed on your panel (Home page and weather pages are affected).

### Time format

Select how you want to see the time displayed on your panel's Home page.

## Weather and Temperature

### Weather entity from HA

Select a Weather entity to use.

When none is selected, the panel uses the first weather entity of your Home Assistant, in alphabetical order of the entity IDs.
Select one here if you have more than one.

Most of the weather integrations are supported, however some may be able to provide more information than others.

We run all of our tests with "Accuweather", so the parameters shown on the panel are targetting this integration and will be shown with your integration when available.
Forecast values that the integration doesn't provide, or provides as something other than a number, are left out of the weather pages.
Forecast values are shown as whole numbers, except where that would hide the changes from day to day:
the pressure in inHg and the precipitation in inches have 2 decimals, the pressure in kPa and the precipitation in mm have 1 decimal.
The pages of the next days show the day icon of the conditions that have a day and a night icon (such as sunny or partly cloudy).
They only show the night icon when every period of that page is at night: with a twice-daily forecast, when the integration marks
all of them as night, and with an hourly forecast, when they all end before sunrise. Daily forecasts always show the day icon.

### Weather pages - Show maximum temperature first

The weather pages show the forecast temperatures as `<min> / <max>` by default.
Enable this option to show them as `<max> / <min>`.
When the forecast has no low temperature for a period (for example in hourly forecasts), the temperature of that period is used to find the minimum.

### Outdoor temperature Sensor (Optional)

Optionally, the value of an outdoor temperature sensor can be used here.
If no separate sensor is used, the value of the weather integration will be used.

### Indoor Temperature Sensor (Optional)

An indoor temperature sensor is not necessary.
Leave the field empty if you want to use the temperature sensor of the NSPanel.
If the value of the sensor needs to be corrected, this can be done via the temperature correction for the NSPanel under HA Devices,
or automatically with a [calibration reference](#nspanel-temperature-sensor---calibration-reference-optional).

### NSPanel Temperature Sensor - Calibration Reference (Optional)

The panel's own temperature sensor reads high because the panel heats itself up, by an amount that varies with its usage.
Select a temperature `sensor`, or a `climate` entity to use its current temperature,
and the panel calibrates its sensor against it automatically.
Place it in the same room, near the panel but not directly above it, as the panel's heat rises.
If the embedded thermostat regulates on this reference directly (see below), place it where the room temperature should be measured instead.

The panel keeps using its own sensor for everything, including the thermostat of the [Climate add-on](addon_climate.md),
so it keeps working on its own while Home Assistant is unavailable.
The reference only adjusts the **Temperature Correction** under HA Devices:

- Calibration starts 30 minutes after the panel boots, once its self-heating has settled.
- Once a minute, the correction moves slowly towards the difference between the reference and the panel's uncorrected reading,
  so short changes in self-heating are averaged out.
- The correction is only changed in whole steps of the Temperature Correction (0.1 °C or 1 °F), and is kept across restarts.
  It changes only once the calibrated value has moved ¾ of a step away (`temp_calibration_hysteresis`), so it does not flip back and forth between two steps.
  On °F builds this means the correction only moves after about 0.4 °C (0.75 °F) of drift.

Calibration pauses and keeps the current correction when:

- the reference is `unavailable`, `unknown` or has no number,
- Home Assistant has been unavailable for longer than `api_stale_grace_period` (30 seconds by default),
  or has not connected yet since the panel started,
- the reference has not changed for 2 hours (`temp_calibration_max_age`), as some sensors keep reporting their last value long after they stopped working, or
- the difference is more than 10 °C (18 °F), which usually means the reference reports in a different unit. A warning is logged.

> [!NOTE]
> The reference must report in the same unit as `temp_units`. The panel's own sensor and thermostat cannot be selected.
> While a reference is selected, changes made to the Temperature Correction by hand are overwritten by the calibration.
> Selecting or changing the reference restarts the panel once, as with any other [API subscription](api_subscribe.md).
> The timings can be changed with [substitutions](substitutions.md#advanced).

#### Self-heating compensation (experimental)

The relays and the display backlight warm the panel, so its reading rises a while after a relay switches on or the display brightens,
and falls again, with a delay, after it switches off or dims.
The panel itself also warms up after each boot, from its processor, Wi-Fi and Bluetooth, and more with some add-ons such as ESPectre,
until its reading settles at a steady offset, usually within an hour.
The calibration above follows these changes only slowly, so the panel can also compensate them on its own, without Home Assistant.
It is off by default (except the warm-up after a boot with the [ESPectre add-on](addon_espectre.md#temperature)): set how much each source warms the sensor with the `temp_self_heating_*` [substitutions](substitutions.md#advanced).

Each source is modelled with two values: how much it raises the reading once it has been on (or at full brightness) for a long time,
and how many minutes the reading takes to cover about 63% of that change.
The panel subtracts the estimated heat from its reading, and the calibration then only learns the offset that is left.
The warm-up after a boot is the exception: the Temperature Correction and the calibration are set on a panel that has warmed up,
so the panel only adds the warm-up still missing, from the full value right after a boot down to nothing once warmed up.
A panel that has warmed up reads the same with or without it.

To find the values, compare the panel's reading with a reference sensor next to it, with nothing else changing:
switch a relay on for an hour, then off, and note how far the reading moves and how fast; do the same with the display at full brightness and asleep.
For the warm-up after a boot, restart a panel that has been off for a while, and note how far its reading rises above the reference and how fast.
Keep the Temperature Correction set for the warmed-up panel: the compensation only covers the first hour after each boot, when that correction alone reads too low.

> [!NOTE]
> The heat of a relay depends on the current of its load, so a relay's value only fits a load that draws about the same current.
> The estimated heat starts from a cold panel at boot, so after a quick restart, with a panel that is still warm, the reading is too high at first and settles within a few time constants.
> The compensation is only built into the firmware when at least one of these values is set, so it costs nothing otherwise.

## Home page - Entities States

| Entity | Description | Example |
| --- | --- | --- |
| Home page - Entity State 01-04 (Optional) | Up to four HA entities can be displayed on the home screen. | ![home_page_entity_state_01_04.jpg](pics/home_page_entity_state_01_04.jpg) |
| Home page - Chips 01-07 (optional) | Used to display icons of HA binary entities on the home screen. The icon is displayed when the entity is on/open/true/active. Otherwise, no icon is displayed. | ![chip](pics/home_page_chips.jpg) |
| Custom button 01-07 (Optional) | 7 custom buttons that can be assigned to different entities from your Home Assistant. The behavior of these buttons will depend on the entity's domain, such as light, media player, etc. | ![home_page_custom_buttons.jpg](pics/home_page_custom_buttons.jpg) |

### Home page - Chips - Calendar entities and lead time

A chip can also show a `calendar` entity: its icon is displayed while one of the calendar's events is ongoing.
This works well for waste collection, with one calendar per waste type, each on its own chip with its own icon and color.
In [Waste Collection Schedule](https://github.com/mampfes/hacs_waste_collection_schedule), this is the "Use dedicated calendar" option of each waste type.
Several collections on the same day then show as several chips.

**Calendar chips - Lead time** shows the chips earlier, before the event starts. For example, 9 hours shows the chip of an all-day event from 15:00 the day before.
The setting applies to all calendar chips; at zero (the default) they are shown only during the event.
The panel follows the time on its own clock, so the chip appears on time even when nothing changes in Home Assistant.

### Home page - Entity State 01-04 - How the value is shown

The panel shows these values itself, straight from the Home Assistant states, so they are always up to date,
also while another page is shown or the panel is sleeping.

- **Numbers** are shown with the number of decimals Home Assistant uses for the entity (its display precision) and its unit of measurement.
- **Other states** are shown as Home Assistant reports them (for example `open` or `heating`), without translation.
  Only `on`, `off`, `unavailable` and `unknown` are shown in the language of the panel.
- With **Values - Hide when zero** enabled, a value that rounds to zero is hidden, with its icon.

The number of decimals is sent by the Blueprint when the panel starts.
If the entity has no value at that moment, the number is shown as received until the panel gets its decimals, which it asks for when the first number arrives.

### Home page - Entity State 01-04 - Graph (Optional)

When enabled, tapping the value (or its icon) on the Home page opens a page with a graph of the entity over the last 24 hours, one point per 5 minutes.
The page also shows the current value, the lower and upper bounds of the scale (with a line at each bound) and the local time every 6 hours below the graph.
The current value and the icon use the text and icon colors chosen for that value on the Home page; with the default colors, they use the colors of the theme.
While the page is open, a new point is added every 5 minutes.

The graph is drawn from the 5-minute means that Home Assistant keeps in the recorder statistics, so:

- Only sensors with a `state_class` of `measurement` or `measurement_angle` can be graphed, as Home Assistant keeps mean statistics only for those
  (sensors with `total` or `total_increasing`, like energy meters, have none). For other entities, the value is not tappable.
- The `recorder` integration must be loaded. It is part of `default_config`.
- The newest point is the last complete 5-minute period, so the right end of the graph is 5 to 10 minutes behind. The current value label is live.
- Periods without data repeat the previous value, and periods before the first value are drawn at the bottom of the graph.
- Home Assistant must be connected: the graph takes a second or two to appear when the page opens.

### Home page - Entity State 01-04 - Graph minimum and maximum (Optional)

Fixed lower and upper bounds of the graph, as numbers (e.g. `0` and `3000`). A comma is also accepted as decimal separator (e.g. `0,5`).
Leave a field empty for an automatic bound, from the lowest or highest value of the last 24 hours. For example, set only the minimum to `0` for a power sensor.
These fields appear only when the graph is enabled.

## Alarm Control Panel

An alarm control panel entity can be controlled by your panel.
When you assign the entity here, its icon will be shown as a button on the Home page.

## Climate

With the opt-in [edit feedback](substitutions.md#pages) enabled, the mode highlight and single target temperature keep your latest edit while a Home Assistant climate catches up.
The panel returns to the latest reported values after the timeout. Room temperature still updates during the wait.
This does not affect the embedded thermostat or dual setpoint controls.

### Climate to Control (Optional)

Here you select the main climate entity controlled by your panel.
It is shown as the climate chip on the Home page and controlled on the climate page.
If no climate entity is provided, the climate chip is not shown.

You can optionally use your panel to control a climate system locally, using its temperature sensor and relays.
You will find more details about this on the Add-on Climate documentation.

If you are using the climate add-on, it will create a climate entity in your panel's device page.
You still have to select that entity on this field in the blueprint settings to have it used as your main climate.

The Blueprint recognizes the panel's own thermostat by its default entity ID, ending with `_thermostat`.
If you renamed it in Home Assistant, select it also in **Embedded thermostat - Entity override**, so it keeps being controlled on the panel itself.
Leave that input empty otherwise.

Additional climate entities can be assigned to buttons and will be explained later in this document.

### Alternative climate (Optional)

A second climate entity, used instead of the main climate entity while another entity is on.
For example, the panel can control the floor heating in winter and the air conditioning in summer.

- **Alternative climate - Entity**: the climate entity to use instead of the main one.
- **Alternative climate - Use while on**: a binary sensor, toggle helper, switch or schedule.
  While it is on, the alternative climate entity is used everywhere the main one is: the climate chip, the climate page and its button on the Home page,
  and a hardware button set to the main climate entity, with its bar unless the button has its own state entity.
  When it turns off, the main climate entity is used again.

If either one is empty, the main climate entity is always used.
The alternative can also be the panel's own thermostat ([Climate add-on](addon_climate.md)), which then keeps being controlled on the panel itself.
A climate page that is open when the switch changes keeps the previous entity until it is opened again.

The entity that is not in use keeps running as it is: the Blueprint does not change its mode.
For example, the panel's own thermostat keeps controlling its relays while the air conditioning is shown.
To turn it off, use an automation on the same entity as **Use while on**.

To switch on another condition, such as the state of a heat pump, create a template binary sensor helper
(**Settings** > **Devices & services** > **Helpers** > **Create helper** > **Template** > **Binary sensor**). For example, to use the alternative while the heat pump is not heating:

```jinja
{{ not is_state('climate.heat_pump', 'heat') }}
```

### Embedded Thermostat - Regulate on the Calibration Reference (Optional)

Only used with the [Climate add-on](addon_climate.md) and a [calibration reference](#nspanel-temperature-sensor---calibration-reference-optional).
When enabled, the panel's embedded thermostat controls its relays using the calibration reference directly instead of the panel's calibrated sensor.
See [Temperature source](addon_climate.md#temperature-source) for when it falls back to the panel's sensor.

On the blueprint settings, you will also find settings for sensors and custom buttons to be shown on all the climate pages.

> [!NOTE]
> The panel follows the custom buttons' entities through [API subscriptions](api_subscribe.md), so changing which entity a custom button uses restarts the panel once.

A climate entity with up to five presets (not counting `none`) shows them as buttons in the row of the HVAC mode buttons, when they fit there:
the HVAC modes on the left and the presets on the right, with the active preset in the color of the active HVAC mode (e.g. orange in `heat`).
One tap selects a preset. A tap on the active preset does nothing, and a long press on it leaves the preset (it selects `none`, when the entity has it).
With more presets, or for the embedded thermostat, the page has a preset button instead, as described next.

When a climate entity supports preset modes (like `eco`, `comfort` or `away`), its climate page shows a preset button that opens a list with the available presets.
The button shows the icon of the active preset and, while a preset is active, takes the color of the active HVAC mode.
The standard presets and, for Home Assistant climates, `frost` (e.g. from Versatile Thermostat, a snowflake) have their own icon; any other custom preset uses the generic preset icon.

When a climate entity supports fan modes (like `auto`, `low` or `high`), its climate page also shows a fan mode button, which opens a list with the available fan modes.
The button shows an icon for the active fan mode (`auto`, `off`, `low`, `medium` and `high`), and a generic fan mode icon for any other mode.

## QR Code

The QR Code button on the Home page, which opens the QR Code page, shows by itself when a QR code is set:
from the content entity, or from the fallback static value when no entity is selected or it is unavailable.
When both are empty, the button is hidden.

### QR Code content (Optional)

String, which is shown as a QR Code on the NSPanel.
This can be a simple text, an URL or could also be used for a simplified login to the Wi-Fi.
Here is an example (simply change SSID and password to your credentials and either use "WPA" or "WEP"):

`WIFI:S:SSID;T:WPA/WEP;P:PASSWORD;;`

#### Example

For a network with the following parameters:

- **SSID:** my_ssid
- **Pass:** MySecurePa$$w0rd
- **Type:** WPA

Your QR code string will look like this:

`WIFI:S:my_ssid;T:WPA;P:MySecurePa$$w0rd;;`

For more details about these specifications, please visit the [WPA3™ Specification v3.1, chapter 7](https://www.wi-fi.org/system/files/WPA3%20Specification%20v3.1.pdf#page=24).

## Hardware Buttons

### Visibility Pages

Choose the pages where the bars, indicating the status of entities linked to hardware buttons, will be displayed.

By default, the bars are displayed only on the home page.
If none of the selected pages is valid, the bars are displayed on the home page.

### Labels Pages

Choose the pages where the labels of the hardware buttons will be displayed.
Currently available: Home (default) and Screen saver (sleep) page.
If none of the selected pages is valid, the labels are displayed on the home page.
The labels are not visible on the US landscape model.

### Labels Size

Size of the labels of the hardware buttons: **Normal** (default) or **Large**.
The large labels are easier to read from a distance, with a 26 px font for text and 32 px for icons (instead of 18 px and 24 px).
They fit fewer characters in the same width, so keep the text short.

### Activate Relay x local Fallback (Optional)

Normally, the internal relays of the NSPanels are triggered via HA.
If the NSPanel loses Wi-Fi connection or HA is down, the hardware button can then switch the corresponding relay directly.

### Relay x - Entity override (Optional)

When the entity selected for a hardware button is the panel's own relay (relay 1 for the left button, relay 2 for the right button),
a short press toggles the relay on the panel itself: immediately, and also when Home Assistant or the Blueprint automation is not available.

The Blueprint recognizes the panel's relay by its default entity ID, ending with `_relay_1` or `_relay_2`.
Leave this input empty to keep that automatic detection.

Select an entity only when the relay is not recognized:

- The entity ID of the relay was renamed in Home Assistant.
- You use an entity created from the relay, like a light created with **Show as**.

Select the entity that represents the relay, the same one selected for the hardware button.

> [!NOTE]
> This is different from the local fallback above, which only acts while the panel is not connected to Home Assistant.

### Left/Right Hardware Button - Entity (Optional)

The entity that should be switched with the left/right hardware button.

Old-style groups (`group.*`) are supported: a press turns all members off when the group is on, and on when the group is off, so all members end up in the same state.
Members must support `turn_on`/`turn_off` (e.g. lights, switches, fans or covers); groups of locks are not supported.

### Left/Right Hardware Button - Label (Optional)

Label on the screen above the corresponding hardware button, shown on the pages selected in [Labels Pages](#labels-pages).
It can show a text or an icon:

- **Label type:** `Text` (default) shows the label text, and `Icon` shows the label icon. Only the input of the selected type is shown.
- **Label text:** text shown when the label type is `Text` (10 characters are supported).
- **Label icon:** icon shown when the label type is `Icon`, from the [icon cheatsheet](https://edwardtfn.github.io/NSPanel-Easy/icons/cheatsheet.html).
  If not set, the icon of the state indicator entity is used (or of the controlled entity, when no state indicator entity is set), falling back to its device class and domain icons.
  The icon is resolved when the panel syncs with the Blueprint, and does not change with the entity state.
- **Text color:** color of the label, shown only when the label shows something: a label text, or the label type `Icon`.

While Home Assistant is not connected, the label is dimmed, as the button has no effect.
When [`page_unavailable_sound`](substitutions.md) is enabled, pressing it then plays a tone, and blinks the Wi-Fi icon on the home page.
A hold or a double click has the same feedback, as only Home Assistant acts on it.
This does not apply when the button controls its relay locally or with [Activate Relay x local Fallback](#activate-relay-x-local-fallback-optional), as the button keeps working.

### Left/Right Hardware Button hold assignment - VALUE (optional)

Selection of what action should happen when the button is pressed for a longer time.

### Left/Right Hardware Button custom hold action - VALUE (Optional)

Selection of the action to start when holding the button.

## Button Page 01-04

### Button Page 01-04 name - LABEL (Optional)

Text on the respective button screens.

### Buttons 01 - 32 (Optional)

The buttons can be accessed by swiping on the Home Screen and their functions are completely identical.
Either the individual button pages can be accessed one after the other by swiping to the left, or the button pages can be accessed directly by swiping up, down or to the right.

The buttons are numbered as follows:

#### EU and US landscape models

|       | Button Page 1 | Button Page 2 | Button Page 3 | Button Page 4 |
| :--:  | :--:          | :--:          | :--:          | :--:          |
| Row 1 | 01 02 03 04   | 09 10 11 12   | 17 18 19 20   | 25 26 27 28   |
| Row 2 | 05 06 07 08   | 13 14 15 16   | 21 22 23 24   | 29 30 31 32   |

#### US model

|       | Button Page 1             | Button Page 2             | Button Page 3             | Button Page 4             |
| :--:  | :--:                      | :--:                      | :--:                      | :--:                      |
| Row 1 | 01 &nbsp;&nbsp;&nbsp; 02  | 09 &nbsp;&nbsp;&nbsp; 10  | 17 &nbsp;&nbsp;&nbsp; 18  | 25 &nbsp;&nbsp;&nbsp; 26  |
| Row 2 | 03 &nbsp;&nbsp;&nbsp; 04  | 11 &nbsp;&nbsp;&nbsp; 12  | 19 &nbsp;&nbsp;&nbsp; 20  | 27 &nbsp;&nbsp;&nbsp; 28  |
| Row 3 | 05 &nbsp;&nbsp;&nbsp; 06  | 13 &nbsp;&nbsp;&nbsp; 14  | 21 &nbsp;&nbsp;&nbsp; 22  | 29 &nbsp;&nbsp;&nbsp; 30  |
| Row 4 | 07 &nbsp;&nbsp;&nbsp; 08  | 15 &nbsp;&nbsp;&nbsp; 16  | 23 &nbsp;&nbsp;&nbsp; 24  | 31 &nbsp;&nbsp;&nbsp; 32  |

When the respective button is pressed, a toggle action is executed or the corresponding page is automatically opened, e.g.
the cover control for covers, etc.
For 2 state buttons (where toggle is the default action), a long press in the button will open it's corresponding page, when supported.

Next to the icon, some buttons show a value: the brightness of a light, the percentage of a fan or a cover, the target temperature of a climate, the humidity of a humidifier,
and the current option of a `select` or `input_select`.
A longer value, such as a select's option, is shown in a smaller font, on up to two lines of about 7 characters (fewer for wide characters, such as Chinese); the rest is not shown.
Button labels are sent once, when the Blueprint starts, so a template in a label keeps that first value: to show the button's own state, use its value instead.

With the opt-in [edit feedback](substitutions.md#pages) enabled, the highlight in a `select` or `input_select` picker follows your latest tap, even when you tap several options quickly.
If you return before Home Assistant reports that option, the button value shows `...` while waiting.
After the timeout from the last tap, the panel shows the latest reported value even if the request failed.
This affects display feedback only. Each selection still goes to Home Assistant.

The light page shows the active effect under its effect button, and the fan page shows the active preset mode under its mode button, so the current mode is visible without opening the list.
A fan with up to five preset modes and no speed control shows its preset modes as buttons instead, with the active one highlighted.

For each button an own name can be specified optionally.
The name shows under the icon, aligned to the left, on up to two lines: lines break between words, as the words fit the width of the button,
and a name longer than two lines ends with `...`.

All buttons offer the possibility to optionally confirm the execution of the action.
This can be activated or deactivated separately for each button via *"Confirm execution of the button press"*.

## Entity Page 01-04

### Activate Entity Page (Optional)

This option activates the entity pages on the Home Screen.
The entity pages can be used for example to display values or statuses of entities on the individual pages.

### Entity Page 01-04 name - LABEL (Optional)

Naming of the corresponding Entity Screens.

### Entity 01 - 32 (Optional)

The entity pages can be accessed by pressing the symbol on the Home Screen and their functions are completely identical.

The entities are numbered as follows:

| Entity page | Entities shown |
| :--:        | :--:           |
| 1           | 01 to 08       |
| 2           | 09 to 16       |
| 3           | 17 to 24       |
| 4           | 25 to 32       |

Additionally there is the possibility to choose an icon of your choice for the Entities button on the Home page.

Of course there is also the possibility to enter a label for each of the 4 pages and the alignment for the values on the entities pages.

## Actionable notifications

In the **Notifications** section, up to 4 actionable notifications show an alert on the panel when an entity changes,
for example a smoke detector, a water leak sensor or a doorbell, and run your actions when the alert is answered on the panel.
Each notification's settings appear once its entity is selected.

| Setting | What it does |
| :- | :- |
| Entity | The entity that shows the notification. Leave empty to disable the notification. |
| Show on state | The state that shows the notification, `on` by default. Leave empty to show it on every state change, as needed for a doorbell `event` entity or a `button` entity. |
| Title and Message | The text shown. Templates are accepted. The notification is not shown when the message is empty. |
| Sound | Panel setting (the **Sound - Notification** switch, off by default), play once, or repeat every 5 seconds (until read, or for 1 or 5 minutes). See below. |
| Close after | The notification is cleared on its own after this time, without running any action. `0` keeps it until it is answered. |
| Keep the display on | The display stays on at its regular brightness for this time, or until the notification is closed. `0` follows the usual display timeouts. |
| Accept action | Runs when the check mark is pressed on the panel, e.g. unlock the door. |
| Dismiss action | Runs when the cross is pressed on the panel. |

All sound options but the panel setting play even with the **Sound - Notification** switch off.
A sound repeated for 1 or 5 minutes goes silent after that time, while the notification stays until it is answered.

Either button closes the notification, so an action cannot run later from an old notification.
A state change from or to `unknown` or `unavailable` shows nothing, so a notification does not appear again when an entity comes back after a restart.
The exception is an `event` entity, such as a doorbell, changing from `unknown`: a new one has no previous event, so its first event comes from `unknown` and shows the notification.
An `event` entity keeps its last event across restarts, so it does not show the notification again then.
When an entity is used by more than one notification, the first one set for the new state is shown.

A new notification replaces the one on the screen, and its actions replace the previous ones.
The buttons keep their icons (check mark and cross); custom button labels are not supported yet.

To show notifications from your own automations instead, see the [`notification_show` action](api.md#notification-show-action-notification_show)
and its [actionable notification options](api.md#actionable-notifications).

## Versioning

### Version check - Ignore older ESPHome firmware

By default, the Blueprint stops when the panel's ESPHome firmware is older than the minimum version the Blueprint requires,
because that firmware may not have registered all the API actions the Blueprint calls.
This minimum only changes when a release makes the Blueprint depend on a newer firmware,
so updating the Blueprint does not always require updating the firmware.
Keeping all components on the same version is still recommended.

The firmware also reports its API version in every event it sends to Home Assistant.
When the firmware has removed or changed API actions this Blueprint calls, the Blueprint stops and asks for a Blueprint update.
This check cannot be bypassed, as the Blueprint would only call actions the firmware no longer supports.

Enable this option to keep the Blueprint running while you update your firmware.
Features that need a newer firmware will not work until the update is completed,
and the version mismatch notification is still created.

### Custom actions for version mismatches (Optional)

For advanced users, the Blueprint can run your own actions when it detects a version mismatch. If these are left empty, nothing changes.

| Input | When it runs |
| ----- | ------------ |
| ESPHome firmware outdated | The firmware is older than the Blueprint requires. Runs when the automations are reloaded (e.g. after a Blueprint re-import) or Home Assistant starts. |
| TFT file outdated | The TFT file is older than the firmware requires. Runs when the panel boots and reports its versions. |
| Blueprint outdated | The firmware requires a newer Blueprint. Runs when the panel boots and reports its versions. |

The Blueprint variables are available in your templates,
including `blueprint_version`, `min_esphome_version_string`, `api_version`, `nspanel_name`, `nspanel_full_name` and `nspanel_deviceid`.
The description of each input in the Blueprint lists the variables relevant to it.

These actions run inside the Blueprint, so an error stops the current run, and waits or delays hold it.
For long tasks, such as compiling and installing a new firmware, call a script with `script.turn_on`, which returns immediately:

```yaml
action: script.turn_on
target:
  entity_id: script.nspanel_update_firmware
data:
  variables:
    panel: "{{ nspanel_name }}"
    tag: "v{{ blueprint_version }}"
```

> [!NOTE]
> Release tags use the format `v<version>`. To build the firmware from the same release as your Blueprint,
> reference the NSPanel Easy package with a substitution (e.g. `ref: ${nspanel_easy_ref}`,
> with a default such as `nspanel_easy_ref: latest` under `substitutions:`)
> and pass the tag when compiling: `esphome -s nspanel_easy_ref v<version> compile <config>.yaml`.
> Do not name this substitution `version`, as that name is already used by NSPanel Easy for the firmware version.

## Screensaver

### Wake-up sensors (Optional)

Binary sensors (like motion, occupancy, doors or windows) that wake up the panel when they turn `On`.
The panel is kept on while any of these sensors is `On`, and the dim and sleep timeouts start counting once all of them are `Off`.
While Home Assistant is disconnected, the sensors are ignored.

## Advanced Settings

### System settings - Decimal Separator

Choose the decimal separator for displaying numbers.

### Delay to avoid synchronization problems

If the Wi-Fi signal is poor, you may have issues when loading some pages.
If this happens, try to increase this delay as that may help.

### Nextion TFT File Folder (Optional)

Specify the path to the folder containing the Nextion TFT file. This is to be used together with the option nextion_upload_tft on the "Display model" option on the device's page.

## Example Screenshots

![Blueprint 01](pics/ha_blueprint_01.png)
![Blueprint 02](pics/ha_blueprint_02.png)
![Blueprint 03](pics/ha_blueprint_03.png)
![Blueprint 04](pics/ha_blueprint_04.png)
![Blueprint 05](pics/ha_blueprint_05.png)
