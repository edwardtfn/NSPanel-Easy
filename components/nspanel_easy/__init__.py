# __init__.py
"""ESPHome component entry point for NSPanel Easy.

Registers the ``NSPanelEasyComponent`` C++ class with the ESPHome build
system, validates the user-supplied YAML configuration, and emits the
corresponding C++ code and ESP-IDF sdkconfig options during code generation.

Supported configuration keys
-----------------------------
- ``psram_clk_pin``            - GPIO number for the PSRAM clock signal.
- ``psram_cs_pin``             - GPIO number for the PSRAM chip-select signal.
- ``require_disarm_before_rearm`` - Gate re-arm on an explicit disarm first.
- ``dynamic_translations``     - Display text of entity states (and select options), by entity ID.
- ``on_setup``                 - Automation trigger fired once on device setup.
- ``on_dump_config``           - Automation trigger fired on config dump.
"""

from esphome import automation
from esphome import pins
from esphome.components import globals as globals_component
from esphome.components import nextion, text_sensor
from esphome.components.esp32 import add_idf_sdkconfig_option
from esphome.const import (CONF_ID, CONF_TRIGGER_ID)
from esphome.core import CORE, coroutine_with_priority
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.helpers import cpp_string_escape
import logging
from pathlib import Path
import re
import subprocess

AUTO_LOAD = ["json"]  # Entity snapshots from the Blueprint are JSON (entity_snapshot.cpp)
CODEOWNERS = ["@edwardtfn"]

_LOGGER = logging.getLogger(__name__)

nspanel_easy_ns = cg.esphome_ns.namespace('nspanel_easy')

CONF_DECIMAL_SEPARATOR_ID = "decimal_separator_id"
CONF_DETAILED_ENTITY_ID = "detailed_entity_id"
CONF_DYNAMIC_TRANSLATIONS = "dynamic_translations"
CONF_LANGUAGE = "language"
CONF_NEXTION_ID = "nextion_id"
CONF_ON_DUMP_CONFIG = "on_dump_config"
CONF_ON_SETUP = "on_setup"
CONF_UNITS_SEPARATOR_ID = "units_separator_id"
PSRAM_CLK_PIN = "psram_clk_pin"
PSRAM_CS_PIN = "psram_cs_pin"
REQUIRE_DISARM_BEFORE_REARM = "require_disarm_before_rearm"

NSPanelEasyComponent = nspanel_easy_ns.class_("NSPanelEasyComponent", cg.Component)
_ENTITY_ID_RE = re.compile(r"[a-z0-9_]+\.[a-z0-9_]+")  # Used with fullmatch (no trailing newline)
_COMMIT_RE = re.compile(r"[0-9a-f]{7,40}")  # Used with fullmatch on the abbreviated commit hash
_TREE_RE = re.compile(r"[0-9a-f]{40}|[0-9a-f]{64}")  # Used with fullmatch on a full tree id (SHA-1 or SHA-256)
HMI_SOURCE_ID_LENGTH = 7  # Characters of the tree id kept, the same as hmi_build.sh


def _source_commit():
    """Return the abbreviated commit hash of the source this component was built from.

    ESPHome fetches a ``git`` external component into a clone checked out at the requested ``ref``,
    and a local source is usually a clone too, so the commit tells exactly which code a build is made of,
    even when the ``ref`` is a branch (issue #960). When the component's files differ from that commit
    (a local source with changes), ``-dirty`` is appended, so the commit is not taken for the code built.

    Returns:
        The abbreviated commit hash, or ``None`` when the source is not a git clone or git is not available.
    """
    component_dir = Path(__file__).resolve().parent
    try:
        result = subprocess.run(
            ["git", "rev-parse", "--short=7", "HEAD"],
            cwd=component_dir,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        # Only the component's own files: the rest of a clone does not change the code it builds
        status = subprocess.run(
            ["git", "status", "--porcelain", "--", "."],
            cwd=component_dir,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
    except (OSError, subprocess.SubprocessError) as err:
        _LOGGER.debug("Source commit not available: %s", err)
        return None
    commit = result.stdout.strip()
    if result.returncode != 0 or not _COMMIT_RE.fullmatch(commit):
        _LOGGER.debug("Source commit not available: %s", result.stderr.strip())
        return None
    if status.returncode != 0:
        _LOGGER.debug("Source status not available: %s", status.stderr.strip())
        return None
    if status.stdout.strip():
        return f"{commit}-dirty"
    return commit


def _hmi_source_id():
    """Return the id of the display source (``hmi/src``) in the source this component was built from.

    ``hmi_build.sh`` writes the same id into each TFT it builds (the start of the git tree id of ``hmi/src``), so a
    development TFT built from the same display source as the firmware reports the same id (issue #965). ESPHome's
    clone of the external component is shallow, but holds the trees of its commit, so the id is known without history.

    Returns:
        The source id, or ``None`` when the source is not a git clone with ``hmi/src``, git is not available, or the
        display source has local changes (its tree id would not be the one a build of those files gets).
    """
    component_dir = Path(__file__).resolve().parent
    try:
        # "HEAD:<path>" is relative to the root of the clone; ":/" is the root in a pathspec
        result = subprocess.run(
            ["git", "rev-parse", "--verify", "--quiet", "HEAD:hmi/src"],
            cwd=component_dir,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
        status = subprocess.run(
            ["git", "status", "--porcelain", "--", ":/hmi/src"],
            cwd=component_dir,
            capture_output=True,
            text=True,
            timeout=10,
            check=False,
        )
    except (OSError, subprocess.SubprocessError) as err:
        _LOGGER.debug("Display source id not available: %s", err)
        return None
    tree = result.stdout.strip()
    if result.returncode != 0 or not _TREE_RE.fullmatch(tree):
        _LOGGER.debug("Display source id not available: no hmi/src in the source")
        return None
    if status.returncode != 0 or status.stdout.strip():
        _LOGGER.debug("Display source id not available: hmi/src has local changes")
        return None
    return tree[:HMI_SOURCE_ID_LENGTH]


def _translation_state(key):
    """Return the raw state a ``dynamic_translations`` key stands for.

    YAML reads unquoted ``on``/``off`` (and ``yes``/``no``, ``true``/``false``) as booleans.
    Home Assistant reports binary states as ``on``/``off``, so booleans are mapped to those;
    numbers (e.g. a select option ``1``) are used as their text. Passed through a substitution
    (the supported way to set it), a boolean key arrives as the text ``True`` or ``False``, which
    Home Assistant never uses as a state, so those texts are mapped the same way.

    Args:
        key: A key of an entity's mapping, as YAML loaded it.

    Returns:
        The raw state as text.

    Raises:
        cv.Invalid: When the key is empty or not a scalar.
    """
    if isinstance(key, bool):
        return "on" if key else "off"
    if key in ("True", "False"):  # A boolean key, as a substitution passes it on
        return "on" if key == "True" else "off"
    if isinstance(key, (int, float)):
        return str(key)
    if isinstance(key, str) and key != "":
        return key
    raise cv.Invalid(f"Invalid state '{key}': use the state (or select option) exactly as Home Assistant shows it")


def _validate_dynamic_translations(value):
    """Validate the ``dynamic_translations`` mapping and flatten it into sorted entries.

    Expected format: ``{entity_id: {state: text}}``. Entity IDs must look like Home Assistant
    entity IDs (``domain.object_id``). Texts must be non-empty strings; a boolean text (e.g. an
    unquoted ``Yes``, which arrives as ``True`` through a substitution) is rejected, as YAML has
    already changed it.

    Args:
        value: The value of ``dynamic_translations`` (an empty mapping, or ``None``, disables it).

    Returns:
        A list of ``(entity_id, state, text)`` tuples, sorted by entity ID and state, as the
        firmware's lookup expects.

    Raises:
        cv.Invalid: When the mapping does not follow the format above.
    """
    if value is None or value == "":
        return []
    if not isinstance(value, dict):
        raise cv.Invalid("dynamic_translations must be a mapping of entity IDs to their translated states")
    entries = []
    for entity_id, states in value.items():
        if not isinstance(entity_id, str) or not _ENTITY_ID_RE.fullmatch(entity_id):
            raise cv.Invalid(f"dynamic_translations: '{entity_id}' is not a valid entity ID (e.g. 'select.room_mode')")
        if not isinstance(states, dict) or not states:
            raise cv.Invalid(f"dynamic_translations: '{entity_id}' must map its states to texts, e.g. 'cool: Cooling'")
        seen = set()
        for key, text in states.items():
            state = _translation_state(key)
            if state in seen:
                raise cv.Invalid(f"dynamic_translations: state '{state}' of '{entity_id}' is defined twice")
            seen.add(state)
            # A boolean text (e.g. an unquoted Yes), also as the text a substitution turns it into
            if isinstance(text, bool) or text in ("True", "False"):
                raise cv.Invalid(f"dynamic_translations: quote the text of '{entity_id}' state '{state}', YAML read it as {text}")
            if isinstance(text, (dict, list)) or text is None or str(text) == "":
                raise cv.Invalid(f"dynamic_translations: the text of '{entity_id}' state '{state}' must be a non-empty text")
            entries.append((entity_id, state, str(text)))
    return sorted(entries, key=lambda entry: (entry[0].encode("utf-8"), entry[1].encode("utf-8")))


# Tables of character widths (font_widths.h) built for each display language, beyond Basic Latin and Latin-1,
# which every language gets. Text in other scripts still wraps, counting an average width for those characters.
LANGUAGE_FONT_WIDTHS = {
    "bg": ["CYRILLIC"],
    "bs": ["LATIN_EXTENDED"],
    "cs": ["LATIN_EXTENDED"],
    "cy": ["LATIN_EXTENDED"],
    "el": ["GREEK"],
    "et": ["LATIN_EXTENDED"],
    "hr": ["LATIN_EXTENDED"],
    "hu": ["LATIN_EXTENDED"],
    "lt": ["LATIN_EXTENDED"],
    "lv": ["LATIN_EXTENDED"],
    "mk": ["CYRILLIC"],
    "pl": ["LATIN_EXTENDED"],
    "ro": ["LATIN_EXTENDED"],
    "ru": ["CYRILLIC"],
    "sk": ["LATIN_EXTENDED"],
    "sl": ["LATIN_EXTENDED"],
    "sr": ["CYRILLIC"],
    "tr": ["LATIN_EXTENDED"],
    "uk": ["CYRILLIC"],
    "vi": ["LATIN_EXTENDED", "VIETNAMESE"],
}

SetupTrigger = nspanel_easy_ns.class_("SetupTrigger", automation.Trigger.template())
DumpConfigTrigger = nspanel_easy_ns.class_("DumpConfigTrigger", automation.Trigger.template())

CONFIG_SCHEMA = cv.Schema({
    cv.Optional(CONF_ID, default="nspanel_easy_component"): cv.declare_id(NSPanelEasyComponent),
    cv.Required(CONF_DECIMAL_SEPARATOR_ID): cv.use_id(globals_component.GlobalsComponent),
    cv.Required(CONF_DETAILED_ENTITY_ID): cv.use_id(text_sensor.TextSensor),
    cv.Optional(CONF_DYNAMIC_TRANSLATIONS, default={}): _validate_dynamic_translations,
    cv.Optional(CONF_LANGUAGE, default="en"): cv.string_strict,
    cv.Required(CONF_NEXTION_ID): cv.use_id(nextion.Nextion),
    cv.Optional(CONF_ON_SETUP): automation.validate_automation(
        {
            cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(SetupTrigger),
        },
    ),
    cv.Optional(CONF_ON_DUMP_CONFIG): automation.validate_automation(
        {
            cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(DumpConfigTrigger),
        },
    ),
    cv.Required(CONF_UNITS_SEPARATOR_ID): cv.use_id(globals_component.GlobalsComponent),
    cv.Optional(PSRAM_CLK_PIN): pins.internal_gpio_output_pin_number,
    cv.Optional(PSRAM_CS_PIN): pins.internal_gpio_output_pin_number,
    cv.Optional(REQUIRE_DISARM_BEFORE_REARM): cv.boolean,
})


def _validate_device_name(config):
    """Reject device names that Home Assistant cannot call actions on.

    Home Assistant names the ESPHome actions ``esphome.<name>_<action>``, with every ``-`` in the
    device name replaced by ``_``. When the action is called from a template, as the Blueprint does,
    Home Assistant rejects names that start with ``_`` or contain ``__``. A device name that starts
    or ends with ``_`` or ``-``, or has two of them in a row, therefore gets no settings from the
    Blueprint, while its events still reach Home Assistant (issue #914).

    Args:
        config: Validated configuration of this component (returned unchanged).

    Returns:
        The configuration, unchanged.

    Raises:
        cv.Invalid: When the device name would produce an action name Home Assistant rejects.
    """
    name = CORE.name or ""
    action_prefix = name.replace("-", "_")
    if action_prefix.startswith("_") or action_prefix.endswith("_") or "__" in action_prefix:
        suggested = "_".join(part for part in action_prefix.split("_") if part)
        raise cv.Invalid(
            f"The device name '{name}' cannot be used with the NSPanel Easy Blueprint: "
            "it must not start or end with '_' or '-', nor have two of them in a row, "
            "otherwise Home Assistant rejects the actions the Blueprint calls on the panel. "
            f"Change 'device_name' in your substitutions (or 'name', if your configuration sets it) to e.g. '{suggested}'. "
            "See https://edwardtfn.github.io/NSPanel-Easy/error_initializing.html#blueprint-is-not-detected"
        )
    return config


FINAL_VALIDATE_SCHEMA = _validate_device_name


@coroutine_with_priority(1.0)
async def to_code(config):
    """Generate C++ code and sdkconfig options for the NSPanel Easy component.

    This coroutine is called by the ESPHome code-generation pipeline.  It:

    - Instantiates the ``NSPanelEasyComponent`` C++ object and registers it as an ESPHome component.
    - Wires up any ``on_setup`` / ``on_dump_config`` automation triggers declared in the configuration.
    - Emits a deprecation warning when the Arduino framework is in use.
    - Forwards optional PSRAM pin settings to the ESP-IDF sdkconfig.
    - Defines ``USE_REQUIRE_DISARM_BEFORE_REARM`` when requested
    - Defines ``USE_NSPANEL_EASY_FONT_WIDTHS_<SCRIPT>`` for the character width tables of the display language
    - Writes the ``dynamic_translations`` table into flash and defines ``USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS``,
      only when it has entries
    - Defines ``NSPANEL_EASY_SOURCE_COMMIT`` with the commit of the source, when it is known
    - Defines ``NSPANEL_EASY_HMI_SOURCE_ID`` with the id of the display source in it, when it is known
    - Unconditionally defines ``USE_NSPANEL_EASY`` plus the global ``esphome::nspanel_easy`` namespace alias.

    Args:
        config: Validated configuration dictionary produced by
                :data:`CONFIG_SCHEMA`.
    """
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    for conf in config.get(CONF_ON_SETUP, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        await automation.build_automation(trigger, [], conf)

    for key, target in (
        (CONF_DECIMAL_SEPARATOR_ID, "decimal_separator_str"),
        (CONF_UNITS_SEPARATOR_ID, "units_separator_str"),
    ):
        global_ = await cg.get_variable(config[key])
        cg.add(cg.RawStatement(f"esphome::nspanel_easy::{target} = &{global_}->value();"))

    for conf in config.get(CONF_ON_DUMP_CONFIG, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        await automation.build_automation(trigger, [], conf)

    detailed = await cg.get_variable(config[CONF_DETAILED_ENTITY_ID])
    cg.add(cg.RawStatement(f"esphome::nspanel_easy::detailed_entity_sensor = {detailed};"))

    disp = await cg.get_variable(config[CONF_NEXTION_ID])
    cg.add(cg.RawStatement(f"esphome::nspanel_easy::nextion_display = {disp};"))

    # Arduino framework deprecation warning
    if CORE.using_arduino:
        _LOGGER.warning("Arduino framework deprecated. Migrate to ESP-IDF.")

    if PSRAM_CLK_PIN in config:
        clk_pin = config[PSRAM_CLK_PIN]
        add_idf_sdkconfig_option("CONFIG_D0WD_PSRAM_CLK_IO", clk_pin)

    if PSRAM_CS_PIN in config:
        cs_pin = config[PSRAM_CS_PIN]
        add_idf_sdkconfig_option("CONFIG_D0WD_PSRAM_CS_IO", cs_pin)

    if REQUIRE_DISARM_BEFORE_REARM in config and config[REQUIRE_DISARM_BEFORE_REARM]:
        cg.add_define("USE_REQUIRE_DISARM_BEFORE_REARM")

    for script in LANGUAGE_FONT_WIDTHS.get(config[CONF_LANGUAGE].lower(), []):
        cg.add_define(f"USE_NSPANEL_EASY_FONT_WIDTHS_{script}")

    translations = config.get(CONF_DYNAMIC_TRANSLATIONS, [])
    if translations:
        # An empty C++ array is not allowed, so the table (and its define) exists only with entries
        rows = ",\n".join(
            f"    {{{cpp_string_escape(entity_id)}, {cpp_string_escape(state)}, {cpp_string_escape(text)}}}"
            for entity_id, state, text in translations
        )
        cg.add_define("USE_NSPANEL_EASY_DYNAMIC_TRANSLATIONS")
        cg.add_global(cg.RawStatement(
            "namespace esphome::nspanel_easy {\n"
            f"const DynamicTranslation DYNAMIC_TRANSLATIONS[] = {{\n{rows}\n}};\n"
            f"const size_t DYNAMIC_TRANSLATIONS_COUNT = {len(translations)};\n"
            "}  // namespace esphome::nspanel_easy"
        ))

    commit = _source_commit()
    if commit:
        cg.add_define("NSPANEL_EASY_SOURCE_COMMIT", commit)

    hmi_source_id = _hmi_source_id()
    if hmi_source_id:
        cg.add_define("NSPANEL_EASY_HMI_SOURCE_ID", hmi_source_id)

    cg.add_define("USE_NSPANEL_EASY")
    cg.add_global(cg.RawExpression("using namespace esphome::nspanel_easy"))
