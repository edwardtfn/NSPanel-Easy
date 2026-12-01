# Add-on: Panel Lock

## Description

A child lock for the panel, switched on and off from Home Assistant. While the panel is locked:

- the display stays on the screensaver, with its touch screen off, so it cannot be woken up or used;
- the hardware buttons do nothing: the relays are not toggled, and no click reaches Home Assistant or the Blueprint.

Everything else keeps working: Home Assistant can still switch the relays, the embedded thermostat keeps regulating,
and the panel keeps reporting its sensors.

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

## Usage

The add-on creates a switch, **Panel lock**, in the panel's device in Home Assistant.

- **On:** the panel goes to the screensaver and turns its touch off.
- **Off:** the touch is back. Touching the screen opens the wake-up page, as usual.

The lock is kept when the panel restarts.

You can switch it from a dashboard or from an automation, for example to lock the panel in a child's room at bedtime:

```yaml
automation:
  - alias: Lock the bedroom panel at bedtime
    triggers:
      - trigger: time
        at: "20:00:00"
    actions:
      - action: switch.turn_on
        target:
          entity_id: switch.bedroom_panel_panel_lock  # Replace with your panel's entity
```

## Limitations

- There is no way to unlock the panel from the panel itself: the lock is switched only from Home Assistant.
  If Home Assistant is down, the panel stays as it is. A PIN code to unlock it on the panel is a planned next step.
- Pages opened by Home Assistant while the panel is locked, such as a notification, are closed right away.
- The boot page is not locked, as it shows what is wrong when ESPHome cannot start.
