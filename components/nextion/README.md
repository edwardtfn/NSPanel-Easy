# Nextion component (temporary copy)

This folder is a temporary copy of the ESPHome `nextion` component, taken from
[esphome/esphome#21697](https://github.com/esphome/esphome/pull/21697) (commit `25b4cfcc064c1d408fd69f685b5b205da791743e`).
It is loaded by `external_components` in `esphome/nspanel_esphome_base.yaml`, in place of the component bundled with ESPHome.

That pull request makes page drawing faster and safer on the panel:

- Commands held back by `command_spacing` are sent as soon as the spacing has elapsed,
  instead of waiting for the next main loop pass (about 1.5 times faster page drawing).
- Sending pauses while 16 commands are unanswered, so a burst (such as the full redraw after boot)
  no longer overflows the display's serial buffer (`0x24`).
- An answer lost after a display restart or a buffer overflow no longer blocks the queue.
- The setup commands are sent again when only the display restarts.

The files are unchanged from that commit.
The C++ code is the same as in ESPHome 2026.11, plus the changes of that pull request.

## Removal

Remove this folder, and the `nextion` entry from `external_components` in `esphome/nspanel_esphome_base.yaml`,
once the pull request is merged and the minimum ESPHome version supported by the project includes it.

## License

This code comes from [ESPHome](https://github.com/esphome/esphome) and keeps ESPHome's licensing:
the C++ files are under the GNU General Public License version 3, and the Python files under the MIT License.
