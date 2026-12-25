# Canvas Page

> [!WARNING]
> This page is intended for **advanced users only**. Using it requires knowledge of Home Assistant
> automations, YAML, Jinja2 templating, and the Nextion drawing instruction set. If you are new
> to any of these, a good starting point is to experiment with the built-in pages first. A capable
> AI assistant can also help you adapt the examples below to your specific use case.

The **canvas** page is a blank display page with a standard header (icon, title, and close button).
Everything below the header is empty and fully under your control — you draw content on it by
sending commands to the Nextion display from a Home Assistant automation.

This page is for users who want to display custom information that does not fit any of the
built-in pages.

## How it works

The pattern has two parts:

1. **A Home Assistant script** that navigates to the canvas page. You assign this script to a
   button in the project so that pressing the button opens the page.
2. **A Home Assistant automation** triggered when the panel reports that the canvas page is active.
   The automation draws whatever content you want by sending Nextion commands through the
   `esphome.<panel_name>_component_text_list` action.

### Sending raw Nextion commands

Raw display commands are sent with the `component_text_list` action, targeting the special
memory namespace `page: mem`, `id: command`. Every non-empty element of `txt_list` is forwarded to
the display as an individual Nextion command, in the order given:

```yaml
- action: esphome.<panel_name>_component_text_list
  data:
    page: mem
    id: command
    txt_list:
      - "fill 4,52,442,248,6339"
      - "xstr 12,60,200,32,3,65535,6339,0,1,1,\"Hello\""
```

> [!NOTE]
> The former `command` action (with a single `cmd` parameter) is deprecated and must not be used
> in new automations.

## Step 1 — Create a Home Assistant script to open the page

Create a script in Home Assistant that sends the `page canvas` command to the panel:

```yaml
script:
  open_canvas:
    alias: Open canvas page
    sequence:
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list:
            - "page canvas"
```

You can now assign this script to any button in the project via the Blueprint's button
configuration. Pressing that button will open the canvas page.

### Setting the return page (optional)

By default, pressing the close button on the canvas page returns to the home page.
You can change the return destination by setting `back_page_id` to the numeric ID of the target
page before navigating. Both commands can go in the same `txt_list`, since list elements are
executed in order:

```yaml
script:
  open_canvas_from_buttonpage:
    alias: Open canvas page (return to calling page)
    sequence:
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list:
            # dp = current page ID; use a numeric ID instead to return to a specific page
            - "back_page_id=dp"
            - "page canvas"
```

> [!NOTE]
> A page's numeric ID is its position in the TFT's page list, so it can change with a TFT update.
> Since the TFT of the release after v2026.11.16, `graph` is page 19,
> and the pages from `keyb_num` to `weather05` moved up by one.
> If you use numeric IDs in your customizations, check them after updating the TFT.

### Waking up to the canvas page (optional)

To show your own drawing whenever the panel wakes up, select `canvas` as the device's **Wake-up page**.
The page opens empty, so the automation of step 2 draws it, as it does whenever the page is opened.

While Home Assistant is disconnected, the panel wakes up to the home page instead, as nothing could draw on the canvas.

**Timeout Page** still returns to the home page after its time, as it does on any wake-up page. Set it to `0` to keep the canvas on the display.

## Step 2 — Draw content from a Home Assistant automation

Create an automation triggered by the `sensor.<panel_name>_current_page` sensor changing to
`canvas`. Inside the automation, call `esphome.<panel_name>_component_text_list` with
`page: mem` / `id: command` to issue the drawing instructions, and the same action targeting
the page components to set the header icon and title.

The Nextion display uses a simple drawing instruction set. The key commands are:

| Command | Purpose |
| ------- | ------- |
| `fill x,y,w,h,color` | Fill a rectangle with a solid color |
| `xstr x,y,w,h,font,fg,bg,align,xcen,ycen,"text"` | Draw text inside a bounding box |
| `cirs x,y,r,color` | Draw a filled circle (used for rounded-rectangle corners) |
| `line x1,y1,x2,y2,color` | Draw a straight line |

Colors are in **RGB565** format (16-bit integer). A full reference for the drawing commands is
available in the [Nextion Instruction Set — GUI Designing Commands](https://nextion.tech/instruction-set/#s4).

<!-- markdownlint-disable MD028 -->
> [!IMPORTANT]
> Each command string sent to the display must be **under 255 bytes** after all variables are
> substituted. This limit applies to each element of `txt_list` individually, not to the list as
> a whole. Keep text strings short and avoid complex expressions inside a single element.

> [!NOTE]
> **Group related commands, and add small delays between calls.** Commands within a single
> `txt_list` are dispatched to the display in order, so no delay is needed between them. Ordering
> is not guaranteed between separate action calls, so keep commands that must be painted in
> sequence (a fill and the text drawn on top of it) inside the same list, and add a `delay` of
> **50 ms between action calls**.
>
> There is no hard limit on the number of elements in a `txt_list`, but each one is sent to the
> display as an individual command, so a very long list produces one long burst of UART traffic
> during which the panel cannot react to touch. Split large drawings across several calls.
<!-- markdownlint-enable MD028 -->

### Header components

The canvas page header exposes two components you can set via `component_text_list`:

- `icon_state` — MDI icon, uses the icon font. Set to the icon's Unicode codepoint.
- `page_label` — title text, displayed next to the icon.

For component targets (as opposed to `page: mem`), only the **last** element of `txt_list` is
applied, so pass a one-element list:

```yaml
- action: esphome.<panel_name>_component_text_list
  data:
    page: canvas
    id: icon_state
    txt_list:
      - "\uE0E6"  # mdi:bus

- action: esphome.<panel_name>_component_text_list
  data:
    page: canvas
    id: page_label
    txt_list:
      - "My title"
```

### `xstr` text background

Nextion's `xstr` command always paints a solid background behind the text — there is no
transparency. Set the `bg` parameter to match the background color of whatever surface the text
sits on. If you draw a card rectangle first, use the card color as `bg` for all text inside it.

## Reacting to touches

A touch on the page sends an `esphome.nspanel_easy` event of type `canvas_touch` to Home Assistant,
with the position of the touch, so an automation can make parts of the drawing act like buttons.

| Field | Content |
| ----- | ------- |
| `x`, `y` | Position of the touch in display pixels, from the top left corner (see the [coordinate reference](#nextion-coordinate-reference)) |
| `dimmed` | `"true"` when the display was below its regular brightness: the touch also made it bright again |

The event is sent when the finger touches the screen, not on release. Touches on the header
(the icon, the title and the close button) are not reported. Event data is text, so compare
the numbers after converting them with `int`.

A touch on a dimmed display, or one that is off at night with a dimmed brightness of 0 %, is
usually meant to light it up, not to press what is drawn under the finger. Check `dimmed` to
ignore those.

This example toggles a light when the area `20,60` to `220,140` is touched:

```yaml
triggers:
  - trigger: event
    event_type: esphome.nspanel_easy
    event_data:
      device_name: <panel_name>  # The panel's ESPHome name
      type: canvas_touch
      dimmed: "false"  # Ignore the touch that only lights up the display
conditions:
  - condition: template
    value_template: >-
      {% set x = trigger.event.data.x | int %}
      {% set y = trigger.event.data.y | int %}
      {{ 20 <= x < 220 and 60 <= y < 140 }}
actions:
  - action: light.toggle
    target:
      entity_id: light.living_room
```

## Example: bus departure board

This automation draws a departure board with a card background, a populated header, and up to
5 rows of departures. All geometry and appearance values are in top-level variables for easy
adjustment. Each row is drawn with a single action call, so the badge fill and the text on top of
it are guaranteed to be painted in the right order.

> [!TIP]
> The departure data below is hard-coded for demonstration purposes. In a real application,
> replace the `departures` variable with data from a Home Assistant sensor — for example, a
> RESTful sensor or a custom integration that fetches live departure times from a public
> transit API. The rest of the automation does not need to change.

### Script to open the page

```yaml
script:
  canvas_bus_departures:
    alias: "Open bus departures"
    sequence:
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list:
            - "page canvas"
```

### Automation to draw the board

```yaml
automation:
  - alias: Canvas - Bus departures
    triggers:
      - trigger: state
        entity_id: sensor.<panel_name>_current_page
        to: canvas
    variables:
      # Appearance
      font: 3
      card_bg: 6339        # RGB565_GRAY_DARKEST — adjust to taste
      card_margin: 8
      badge_color: 1694    # transit blue
      # Card geometry
      card_x: 4
      card_y: 52           # just below the 48px header
      card_w: 442          # fits within 450px visible width
      card_h: 248          # fits within 300px visible height limit
      # Table geometry (derived from card)
      row_h: 44
      col_badge_x: "{{ card_x + card_margin }}"
      col_dest_x: "{{ card_x + card_margin + 54 }}"
      col_time_x: "{{ card_x + card_w - card_margin - 72 }}"
      col_time_w: 72
      table_y: "{{ card_y + card_margin }}"
      max_rows: "{{ ((card_h - card_margin * 2) / row_h) | int }}"
      # Departure data — replace with a sensor later
      departures:
        - route: "2"
          destination: "Jelitkowo"
          minutes: "now"
        - route: "8"
          destination: "Jelitkowo"
          minutes: "4 min"
        - route: "2"
          destination: "Lawendowe Wzgorze"
          minutes: "7 min"
        - route: "5"
          destination: "Nowy Port"
          minutes: "10 min"
        - route: "5"
          destination: "Oliwa"
          minutes: "12 min"
    actions:
      # Header icon (mdi:bus) and stop name
      - action: esphome.<panel_name>_component_text_list
        data:
          page: canvas
          id: icon_state
          txt_list:
            - "\uE0E6"

      - action: esphome.<panel_name>_component_text_list
        data:
          page: canvas
          id: page_label
          txt_list:
            - "Wyspianski"

      # Card background — drawn once before the loop
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list:
            - 'fill {{ card_x }},{{ card_y }},{{ card_w }},{{ card_h }},{{ card_bg }}'

      # Allow the card fill to complete before drawing text on top
      - delay:
          milliseconds: 50

      # Rows — one call per row keeps the badge fill and its text in order
      - repeat:
          count: "{{ [departures | count, max_rows] | min }}"
          sequence:
            - variables:
                dep: "{{ departures[repeat.index - 1] }}"
                ry: "{{ table_y + (repeat.index - 1) * row_h }}"
                badge_y: "{{ ry + (row_h - 36) // 2 }}"

            - action: esphome.<panel_name>_component_text_list
              data:
                page: mem
                id: command
                txt_list:
                  # Route badge background
                  - 'fill {{ col_badge_x }},{{ badge_y }},44,36,{{ badge_color }}'
                  # Route number centred in badge
                  - 'xstr {{ col_badge_x }},{{ badge_y }},44,36,{{ font }},65535,{{ badge_color }},1,1,1,"{{ dep.route }}"'
                  # Destination label
                  - 'xstr {{ col_dest_x }},{{ ry }},{{ col_time_x - col_dest_x - 4 }},{{ row_h }},{{ font }},65535,{{ card_bg }},0,1,1,"{{ dep.destination }}"'
                  # Arrival time, right-aligned
                  - 'xstr {{ col_time_x }},{{ ry }},{{ col_time_w }},{{ row_h }},{{ font }},65535,{{ card_bg }},2,1,1,"{{ dep.minutes }}"'

            # Allow the full row to render before starting the next one
            - delay:
                milliseconds: 50
```

## Example: room tiles that switch the lights

This automation draws a grid of room tiles with the room's name, its temperature and a light
icon. A touch on a tile toggles the room's light, and the tile is drawn again when the light
reports its new state. It uses the [touch events](#reacting-to-touches) of the page.

All three parts are in one automation, so the list of rooms is kept in one place:

- When the canvas page opens, it draws the header and all tiles.
- When one of the lights changes, it draws only that room's tile.
- When a tile is touched, it toggles that room's light. A room without a light (`light: ""`) has no icon and ignores touches.

Open the page with a script as in [step 1](#step-1--create-a-home-assistant-script-to-open-the-page).

```yaml
automation:
  - alias: Canvas - Room tiles
    mode: queued
    triggers:
      - trigger: state
        entity_id: sensor.<panel_name>_current_page
        to: canvas
        id: open
      - trigger: state
        entity_id:  # The lights of the rooms below
          - light.living_room
          - light.kitchen
          - light.bathroom
          - light.bedroom
          - light.nursery
          - light.playroom
          - light.hallway
          - light.stairs
        to: ["on", "off"]
        id: light
      - trigger: event
        event_type: esphome.nspanel_easy
        event_data:
          device_name: <panel_name>  # The panel's ESPHome name
          type: canvas_touch
          dimmed: "false"  # Ignore the touch that only lights up the display
        id: touch
    conditions:
      - condition: state
        entity_id: sensor.<panel_name>_current_page
        state: canvas
    variables:
      rooms:
        - {name: Living room, temperature: sensor.living_room_temperature, light: light.living_room}
        - {name: Kitchen, temperature: sensor.kitchen_temperature, light: light.kitchen}
        - {name: Bathroom, temperature: sensor.bathroom_temperature, light: light.bathroom}
        - {name: Bedroom, temperature: sensor.bedroom_temperature, light: light.bedroom}
        - {name: Nursery, temperature: sensor.nursery_temperature, light: light.nursery}
        - {name: Playroom, temperature: sensor.playroom_temperature, light: light.playroom}
        - {name: Hallway, temperature: sensor.hallway_temperature, light: light.hallway}
        - {name: Office, temperature: sensor.office_temperature, light: ""}
        - {name: Stairs, temperature: sensor.stairs_temperature, light: light.stairs}
      # Tile grid below the header, for the landscape displays (480×320).
      # US Portrait (320×480): columns: 2, tile_w: 150, step_x: 156, and at most 8 rooms (4 rows).
      columns: 3
      grid_x: 4
      grid_y: 52
      tile_w: 144
      tile_h: 84
      step_x: 148  # Tile width plus the gap
      step_y: 88
      bg_off: 6339  # Darkest gray
      bg_on: 6705   # Dark blue
      icon_on: ""   # mdi:lightbulb
      icon_off: ""  # mdi:lightbulb-outline
    actions:
      - choose:
          # A touch: find the tile under the finger and toggle its light
          - conditions: "{{ trigger.id == 'touch' }}"
            sequence:
              - variables:
                  dx: "{{ (trigger.event.data.x | int) - grid_x }}"
                  dy: "{{ (trigger.event.data.y | int) - grid_y }}"
                  col: "{{ dx // step_x if dx >= 0 and dx % step_x < tile_w else -1 }}"
                  row: "{{ dy // step_y if dy >= 0 and dy % step_y < tile_h else -1 }}"
                  index: "{{ row * columns + col if 0 <= col < columns and row >= 0 else -1 }}"
                  light: "{{ rooms[index].light if 0 <= index < rooms | count else '' }}"
              - condition: "{{ light != '' }}"
              - action: light.toggle
                target:
                  entity_id: "{{ light }}"
        # The page opened, or a light changed: draw the tiles
        default:
          - if: "{{ trigger.id == 'open' }}"
            then:
              - action: esphome.<panel_name>_component_text_list
                data:
                  page: canvas
                  id: icon_state
                  txt_list:
                    - ""  # mdi:home
              - action: esphome.<panel_name>_component_text_list
                data:
                  page: canvas
                  id: page_label
                  txt_list:
                    - "Rooms"
          - repeat:
              for_each: >-
                {% if trigger.id == 'open' %}
                  {{ range(rooms | count) | list }}
                {% else %}
                  {% set ns = namespace(tiles=[]) %}
                  {% for room in rooms %}
                    {% if room.light == trigger.entity_id %}
                      {% set ns.tiles = ns.tiles + [loop.index0] %}
                    {% endif %}
                  {% endfor %}
                  {{ ns.tiles }}
                {% endif %}
              sequence:
                - variables:
                    room: "{{ rooms[repeat.item] }}"
                    x: "{{ grid_x + (repeat.item % columns) * step_x }}"
                    y: "{{ grid_y + (repeat.item // columns) * step_y }}"
                    lit: "{{ room.light != '' and is_state(room.light, 'on') }}"
                    bg: "{{ bg_on if lit else bg_off }}"
                    temperature: >-
                      {{ (states(room.temperature) | float) | round(1) ~ '°' if states(room.temperature) | is_number else '' }}
                    icon: "{{ '' if room.light == '' else (icon_on if lit else icon_off) }}"
                - action: esphome.<panel_name>_component_text_list
                  data:
                    page: mem
                    id: command
                    txt_list:
                      - 'fill {{ x }},{{ y }},{{ tile_w }},{{ tile_h }},{{ bg }}'
                      - 'xstr {{ x + 8 }},{{ y + 6 }},{{ tile_w - 16 }},30,2,65535,{{ bg }},0,1,1,"{{ room.name }}"'
                      - 'xstr {{ x + 8 }},{{ y + 46 }},90,30,2,52857,{{ bg }},0,1,1,"{{ temperature }}"'
                      - 'xstr {{ x + tile_w - 38 }},{{ y + 46 }},30,30,7,{{ 65184 if lit else 52857 }},{{ bg }},1,1,1,"{{ icon }}"'
                - delay:
                    milliseconds: 50
```

> [!TIP]
> Each tile is drawn with one action call, so its background and the text on top of it are
> painted in order. To show more per room (an open window, the humidity), add an `xstr` for it
> to the same `txt_list`.

## Example: car status page

This automation draws a car seen from above, with its nose to the right, and puts each reading where
it belongs on the car: the tyre pressures next to the wheels, the charge on the roof, the lock on the
bonnet, and the doors, bonnet and boot in red while they are open. The bottom line lists what needs attention.

Open the page with a script as in [step 1](#step-1--create-a-home-assistant-script-to-open-the-page).
Replace the entities by those of your car's integration, in the `triggers` and in the `variables`.

A reading that is missing or not available is shown in gray, and the bottom line counts it, so the page
does not say `All OK` for something it cannot see. Remove the tyres and openings your car does not report.
If it does not report the charging, the range or the lock, take that reading out of `missing`, so it is not counted,
and its `xstr` lines out of the last action, so it is not drawn.

The drawing is made for the landscape displays (480×320).

```yaml
automation:
  - alias: Canvas - Car status
    mode: restart  # A new change starts the drawing again, with the latest readings
    triggers:
      - trigger: state
        entity_id: sensor.<panel_name>_current_page
        to: canvas
      - trigger: state
        entity_id:  # The entities of the variables below
          - sensor.my_car_battery_level
          - sensor.my_car_range
          - binary_sensor.my_car_charging
          - lock.my_car_doors
          - sensor.my_car_tyre_pressure_rear_left
          - sensor.my_car_tyre_pressure_front_left
          - sensor.my_car_tyre_pressure_rear_right
          - sensor.my_car_tyre_pressure_front_right
          - binary_sensor.my_car_door_rear_left
          - binary_sensor.my_car_door_front_left
          - binary_sensor.my_car_door_rear_right
          - binary_sensor.my_car_door_front_right
          - binary_sensor.my_car_bonnet
          - binary_sensor.my_car_boot
        to: ~  # Ignore changes of the attributes
    conditions:
      - condition: state
        entity_id: sensor.<panel_name>_current_page
        state: canvas
    actions:
      # A car often reports many changes at once: wait for the last one, then draw once
      - delay:
          milliseconds: 200
      - variables:
          title: "My car"
          battery: "{{ states('sensor.my_car_battery_level') }}"
          range_entity: sensor.my_car_range
          charging: "{{ states('binary_sensor.my_car_charging') }}"
          lock: "{{ states('lock.my_car_doors') }}"
          tyre_low: 32  # Warn below this pressure, in the unit of your sensors (e.g. 32 for psi, 2.2 for bar)
          # x and y: position of the wheel
          tyres:
            - {name: Rear left, entity: sensor.my_car_tyre_pressure_rear_left, x: 122, y: 110}
            - {name: Front left, entity: sensor.my_car_tyre_pressure_front_left, x: 280, y: 110}
            - {name: Rear right, entity: sensor.my_car_tyre_pressure_rear_right, x: 122, y: 237}
            - {name: Front right, entity: sensor.my_car_tyre_pressure_front_right, x: 280, y: 237}
          # x, y, w and h: the strip that turns red while it is open
          openings:
            - {name: Rear left door, entity: binary_sensor.my_car_door_rear_left, x: 170, y: 121, w: 44, h: 6}
            - {name: Front left door, entity: binary_sensor.my_car_door_front_left, x: 220, y: 121, w: 44, h: 6}
            - {name: Rear right door, entity: binary_sensor.my_car_door_rear_right, x: 170, y: 225, w: 44, h: 6}
            - {name: Front right door, entity: binary_sensor.my_car_door_front_right, x: 220, y: 225, w: 44, h: 6}
            - {name: Bonnet, entity: binary_sensor.my_car_bonnet, x: 350, y: 153, w: 5, h: 46}
            - {name: Boot, entity: binary_sensor.my_car_boot, x: 88, y: 148, w: 5, h: 56}
          # Colors
          card: 6339    # Darkest gray
          paint: 6741   # The middle of the bonnet
          roof: 8453    # The middle of the roof
          white: 65535
          green: 19818
          red: 63488
          blue: 1694
          gray: 33808
          label: 52857  # Light gray
          # Icon and color for each state of the lock; any other state is unknown
          lock_icons:
            locked: ["\uE33D", 65535]     # mdi:lock
            locking: ["\uE33D", 33808]    # mdi:lock
            unlocking: ["\uE33E", 63488]  # mdi:lock-open
            unlocked: ["\uE33E", 63488]   # mdi:lock-open
            opening: ["\uE33E", 63488]    # mdi:lock-open
            open: ["\uE33E", 63488]       # mdi:lock-open
            jammed: ["\uE8ED", 63488]     # mdi:lock-alert
          lock_icon: "{{ lock_icons.get(lock, ['\uE8EE', gray]) }}"  # mdi:lock-question
          # What needs attention
          warnings: >-
            {% set ns = namespace(items=[]) %}
            {% for tyre in tyres if states(tyre.entity) | is_number and states(tyre.entity) | float < tyre_low %}
              {% set ns.items = ns.items + [tyre.name ~ ' tyre low'] %}
            {% endfor %}
            {% for part in openings if is_state(part.entity, 'on') %}
              {% set ns.items = ns.items + [part.name ~ ' open'] %}
            {% endfor %}
            {{ ns.items + (['Lock jammed'] if lock == 'jammed' else []) }}
          # How many readings are missing or not available
          missing: >-
            {% set ns = namespace(count=0) %}
            {% for value in [battery, states(range_entity)] + (tyres | map(attribute='entity') | map('states') | list) %}
              {% set ns.count = ns.count + (0 if value | is_number else 1) %}
            {% endfor %}
            {% for value in [charging] + (openings | map(attribute='entity') | map('states') | list) %}
              {% set ns.count = ns.count + (0 if value in ['on', 'off'] else 1) %}
            {% endfor %}
            {{ ns.count + (0 if lock in lock_icons else 1) }}
          # As many warnings as fit in the line, then the number of those left out
          summary: >-
            {% set items = warnings + ([missing ~ ' not available'] if missing else []) %}
            {% set ns = namespace(text='', shown=0) %}
            {% for item in items %}
              {% if ns.shown == loop.index0 and (ns.text ~ item) | length <= 46 %}
                {% set ns.text = ns.text ~ (', ' if ns.text else '') ~ item %}
                {% set ns.shown = ns.shown + 1 %}
              {% endif %}
            {% endfor %}
            {{ ns.text ~ (' +%d more' % (items | count - ns.shown) if ns.shown < items | count else '') if items else 'All OK' }}

      # Header
      - action: esphome.<panel_name>_component_text_list
        data:
          page: canvas
          id: icon_state
          txt_list:
            - "\uEB6B"  # mdi:car-electric
      - action: esphome.<panel_name>_component_text_list
        data:
          page: canvas
          id: page_label
          txt_list:
            - "{{ title }}"

      # The car
      # Stop if the page was left meanwhile, as these commands draw on whatever page is open
      - condition: "{{ is_state('sensor.<panel_name>_current_page', 'canvas') }}"
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list:
            - 'fill 4,52,442,248,{{ card }}'
      - variables:
          # Each shape is drawn as a stack of thin lines with curved ends.
          # x and y: the rear end and the middle; half: half of the height; rear and front: how far the ends curve;
          # n: 2 is an ellipse and higher is squarer; colors: from the middle to the edge, for the shading
          shapes:
            # Left mirror
            - {x: 249, y: 114, length: 16, half: 9, rear: 12, front: 4, n: 2,
               colors: [19549, 6741]}
            # Right mirror
            - {x: 249, y: 238, length: 16, half: 9, rear: 12, front: 4, n: 2,
               colors: [19549, 6741]}
            # Body
            - {x: 84, y: 176, length: 278, half: 57, rear: 34, front: 62, n: 2.5,
               colors: [6741, 6741, 6741, 8854, 11033, 19549, 36351, 15258, 4560, 2281]}
            # Windows
            - {x: 112, y: 176, length: 180, half: 45, rear: 26, front: 34, n: 2.3,
               colors: [10631, 10598, 8518, 6405, 6340, 4259, 2146, 2113]}
            # Roof
            - {x: 146, y: 176, length: 106, half: 41, rear: 6, front: 14, n: 2.2,
               colors: [8453, 8453, 8453, 8453, 8453, 8453, 10598, 16970]}
          car: >-
            {% set ns = namespace(commands=[]) %}
            {% for s in shapes %}
              {% for y in range(-s.half, s.half, 2) %}
                {% set edge = (y + 1) | abs / s.half %}
                {% set curve = 1 - (1 - edge ** s.n) ** (1 / s.n) %}
                {% set x = (s.x + s.rear * curve) | round | int %}
                {% set width = s.x + s.length - s.front * curve - x %}
                {% set ns.commands = ns.commands + [
                  'fill %d,%d,%d,2,%d' % (x, s.y + y, width, s.colors[(edge * s.colors | count) | int])] %}
              {% endfor %}
            {% endfor %}
            {{ ns.commands + [
              'fill 92,132,5,8,63488', 'fill 92,212,5,8,63488',
              'fill 334,133,8,6,65535', 'fill 334,213,8,6,65535',
              'fill 300,151,44,1,%d' % shapes[2].colors[8], 'fill 300,200,44,1,%d' % shapes[2].colors[8]] }}
      # In parts, to give the display time to draw
      - repeat:
          for_each: "{{ car | batch(40) | list }}"
          sequence:
            - condition: "{{ is_state('sensor.<panel_name>_current_page', 'canvas') }}"
            - action: esphome.<panel_name>_component_text_list
              data:
                page: mem
                id: command
                txt_list: "{{ repeat.item }}"
            - delay:
                milliseconds: 40

      # Tyre pressures, then doors, bonnet and boot
      - condition: "{{ is_state('sensor.<panel_name>_current_page', 'canvas') }}"
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list: >-
            {% set ns = namespace(commands=[]) %}
            {% for tyre in tyres %}
              {% set value = states(tyre.entity) %}
              {% set known = value | is_number %}
              {% set low = known and value | float < tyre_low %}
              {% set text = value | float | round(1) ~ ' ' ~ (state_attr(tyre.entity, 'unit_of_measurement') or '') if known else '--' %}
              {% set ns.commands = ns.commands + [
                'fill %d,%d,44,5,%d' % (tyre.x, tyre.y, red if low else green if known else gray),
                'xstr %d,%d,100,26,2,%d,%d,1,1,1,"%s"' % (tyre.x - 28, tyre.y - 32 if tyre.y < 176 else tyre.y + 10,
                  red if low else white if known else gray, card, text)] %}
            {% endfor %}
            {% for part in openings if not is_state(part.entity, 'off') %}
              {% set color = red if is_state(part.entity, 'on') else gray %}
              {% set ns.commands = ns.commands + ['fill %d,%d,%d,%d,%d' % (part.x, part.y, part.w, part.h, color)] %}
            {% endfor %}
            {{ ns.commands }}
      - delay:
          milliseconds: 50

      # Charge, lock, range and the line at the bottom
      - condition: "{{ is_state('sensor.<panel_name>_current_page', 'canvas') }}"
      - variables:
          charge: "{{ [[battery | float(0), 0] | max, 100] | min }}"
          charge_text: "{{ battery | float | round(0) | int ~ '%' if battery | is_number else '--' }}"
          charge_color: "{{ blue if charging == 'on' else green }}"
          range_value: "{{ states(range_entity) }}"
          range_text: "{{ range_value | float | round(0) | int if range_value | is_number else '--' }}"
          range_unit: "{{ state_attr(range_entity, 'unit_of_measurement') or 'Range' }}"
          charging_text: "{{ {'on': 'Charging', 'off': ''}.get(charging, 'No data') }}"
      - action: esphome.<panel_name>_component_text_list
        data:
          page: mem
          id: command
          txt_list:
            - 'xstr 154,146,90,38,4,{{ white if battery | is_number else gray }},{{ roof }},1,1,1,"{{ charge_text }}"'
            - 'fill 160,188,78,13,16904'
            - "{{ 'fill 160,188,%d,13,%d' % (charge * 0.78, charge_color) if charge * 0.78 >= 1 else '' }}"
            - 'xstr 298,161,34,30,8,{{ lock_icon[1] }},{{ paint }},1,1,1,"{{ lock_icon[0] }}"'
            - 'xstr 6,150,74,26,2,{{ white if range_value | is_number else gray }},{{ card }},1,1,1,"{{ range_text }}"'
            - 'xstr 6,178,74,22,0,{{ label }},{{ card }},1,1,1,"{{ range_unit }}"'
            - 'xstr 364,164,82,26,1,{{ blue if charging == "on" else gray }},{{ card }},1,1,1,"{{ charging_text }}"'
            - 'xstr 12,276,426,22,1,{{ red if warnings else label }},{{ card }},1,1,1,"{{ summary }}"'
```

> [!TIP]
> To add a reading, add its entity to the triggers and an `xstr` for it to the last action.
> Empty commands are skipped, so a template can return `''` when there is nothing to draw.

## Nextion coordinate reference

### Landscape (EU and US Landscape)

Display resolution: 480×320 px. The right 30 px (x=450 to x=479) are not visible on EU model,
so the effective drawing area is 450×320 px.

```txt
(0,0) ────────────────────── (449,0)  ← 450px visible width
  │  header (icon/title/close) │   ← 48 px tall
  │────────────────────────────│
  │                            │
  │     your content area      │   ← y=50 to y=319
  │                            │
(0,319) ──────────────────(449,319)
```

### Portrait (US Portrait)

Display resolution: 320×480 px. The full width is visible.

```txt
(0,0) ──────────── (319,0)   ← 320px visible width
  │  header         │   ← 48 px tall
  │─────────────────│
  │                 │
  │  content area   │   ← y=50 to y=479
  │                 │
(0,479) ────────(319,479)
```

The `xstr` alignment parameter (7th positional): `0` = left, `1` = centre, `2` = right.

## RGB565 color reference

Use the [Nextion HMI Color Converter](https://nodtem66.github.io/nextion-hmi-color-convert/index.html)
to convert any RGB color to the RGB565 integer value used in drawing commands.

Some common values for quick reference:

| Color | Value |
| ----- | ----- |
| Black | `0` |
| White | `65535` |
| Light gray | `52857` |
| Dark gray | `16904` |
| Darkest gray | `6339` |
| Blue (transit) | `1694` |
| Green | `19818` |
| Red | `63488` |
| Orange | `64704` |
| Indigo | `10597` |
