# Add-on: Panel Lock

## Description

A child lock for the panel, enforced by the firmware. While the panel is locked:

- the touch screen can't be used: the display stays on the screensaver, and a touch only opens a keypad to unlock it with a PIN (when a PIN is set);
- the hardware buttons do nothing, unless you allow them: the relays are not toggled, and no click reaches Home Assistant or the Blueprint.

Everything else keeps working: Home Assistant can still switch the relays, the embedded thermostat keeps regulating,
and the panel keeps reporting its sensors.

The PIN is optional:

- **Without a PIN**, the panel is locked and unlocked only from Home Assistant.
- **With a PIN**, the panel can also be locked and unlocked on the panel itself, even when Home Assistant or the Wi-Fi are not available.
  The PIN is checked by the panel and never sent to Home Assistant.

**To enable this add-on**, add it to the `files` of your ESPHome YAML packages section, then install the firmware again:

```yaml
packages:
  remote_package:
    url: https://github.com/edwardtfn/NSPanel-Easy
    ref: latest
    refresh: 300s
    files:
      - nspanel_esphome.yaml # Basic package
      # Optional add-ons
      - esphome/nspanel_esphome_addon_panel_lock.yaml
```

## Entities

The add-on creates these entities in the panel's device in Home Assistant:

<!-- markdownlint-disable MD013 -->
| Entity | Type | Description |
| :- | :- | :- |
| **Panel lock** | Lock | Locks and unlocks the panel. The state is kept when the panel restarts. |
| **Panel lock PIN** | Text (configuration) | PIN to unlock the panel on its keypad: 4 to 8 digits. Empty for no PIN. |
| **Timeout Panel Lock** | Number (configuration) | Seconds on the screensaver before the panel locks itself (auto-lock). `0` (default) disables it. Only with a PIN set. |
| **Hardware buttons when locked** | Switch (configuration) | On: the hardware buttons keep working while the panel is locked. Off (default): they do nothing. |
<!-- markdownlint-enable MD013 -->

### The PIN entity

The PIN is write-only: once set, Home Assistant shows `********` instead of the PIN, also in the history.
The PIN itself never leaves the panel.

- **To set or change the PIN**, clear the field, type the new PIN and confirm it.
- **To remove the PIN**, clear the field and confirm it. The panel can then only be unlocked from Home Assistant.

A PIN that is not 4 to 8 digits is refused, and the previous PIN is kept.

## Usage

### From Home Assistant

Use the **Panel lock** entity like any other lock, from a dashboard or from an automation.
For example, to lock the panel in a child's room at bedtime:

```yaml
automation:
  - alias: Lock the bedroom panel at bedtime
    triggers:
      - trigger: time
        at: "20:00:00"
    actions:
      - action: lock.lock
        target:
          entity_id: lock.bedroom_panel_panel_lock  # Replace with your panel's entity
```

Home Assistant can always unlock the panel, with or without a PIN set.

> [!NOTE]
> As a lock entity, the panel is also included by automations or scripts that act on all your locks (for example, `entity_id: all`).

### On the panel

When a PIN is set:

- **To lock**, open the settings page and tap the lock icon at the top left. The icon is only shown when a PIN is set.
- **To unlock**, touch the screen. The keypad opens: enter the PIN and confirm. The panel opens the page it usually wakes up to.

Both work also without Home Assistant or Wi-Fi.

### Auto-lock

With **Timeout Panel Lock** above `0` and a PIN set, the panel locks itself after it has been on the screensaver for that many seconds (`1` locks it almost as soon as the screensaver opens).
Like the other timeouts, it can be changed by your automations with the `number.set_value` action (for example, a shorter timeout at night).
Waking the panel before then cancels it, so a quick look does not ask for the PIN; the time counts again from the next screensaver.
The auto-lock also works without Home Assistant or Wi-Fi.

- Without a PIN, the auto-lock does nothing, so the panel is never locked with no way to unlock it on the panel.
- If the panel never goes to the screensaver (its timeout disabled), the auto-lock never starts.
- Unlocking from Home Assistant while the panel is on the screensaver does not start the auto-lock again: it starts the next time the panel goes to the screensaver.

Without a PIN, a touch on the locked panel does nothing.

### Wrong PINs

A wrong PIN clears the field and turns the keypad frame red for a moment.
By default, after 5 wrong PINs in a row, the keypad is blocked for 5 minutes: the PIN field shows the remaining time, and no PIN is checked until it ends.
Unlocking or locking from Home Assistant, or changing the PIN, ends the block right away.

The limit and the time can be changed with substitutions (see [Configuration](#configuration)).
The count of wrong PINs is not kept when the panel restarts.

## Events

Actions on the panel are reported to Home Assistant as `esphome.nspanel_easy` events with `type: panel_lock`, so you can act on them in your automations.
The `event` field tells what happened:

<!-- markdownlint-disable MD013 -->
| `event` | Other fields | When |
| :- | :- | :- |
| `locked` | | The panel was locked on the panel (the settings page). |
| `auto_locked` | | The panel was locked by the auto-lock. |
| `unlocked` | | The panel was unlocked on the panel, with the right PIN. |
| `wrong_pin` | `attempts` | A wrong PIN was entered. `attempts` counts the wrong PINs in a row. |
| `lockout` | `attempts`, `duration` | Too many wrong PINs: the keypad is blocked for `duration` seconds. |
<!-- markdownlint-enable MD013 -->

Locks and unlocks from Home Assistant are not reported as events: they show in the lock entity's history.
Events are only delivered while the panel is connected to Home Assistant.

For example, to get a notification after too many wrong PINs:

```yaml
automation:
  - alias: Panel lock - too many wrong PINs
    triggers:
      - trigger: event
        event_type: esphome.nspanel_easy
        event_data:
          type: panel_lock
          event: lockout
    actions:
      - action: notify.notify
        data:
          message: "Too many wrong PINs on {{ trigger.event.data.device_name }}"
```

## Configuration

<!-- markdownlint-disable MD013 -->
| Substitution | Default | Description |
| :- | :- | :- |
| `panel_lock_max_attempts` | `5` | Wrong PINs in a row that block the keypad. `0` never blocks it. |
| `panel_lock_lockout_time` | `300` | Seconds the keypad stays blocked after too many wrong PINs. |
<!-- markdownlint-enable MD013 -->

## Limitations

- Pages opened while the panel is locked (for example by Home Assistant, such as a notification) are closed right away:
  to the keypad when a PIN is set, otherwise to the screensaver.
- The boot page is not locked, as it shows what is wrong when ESPHome cannot start.
- A PIN entered in Home Assistant's lock dialog is not checked: Home Assistant's own users and permissions decide who can unlock the panel from there.
- The PIN is a child lock, not a security system: it keeps the panel from being used, but whoever can reach the panel's wiring or its firmware can get past it.
