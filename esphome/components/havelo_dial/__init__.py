"""The dial as an ESPHome component.

Without any devices listed it asks Home Assistant for all of them. With a list, it can only control those.
"""

from pathlib import Path
import subprocess

import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import time as time_
from esphome.const import CONF_ENTITY_ID, CONF_ID, CONF_NAME, CONF_TIME_ID
from esphome.core import CORE

DEPENDENCIES = ["api"]
CONF_FANS = "fans"
CONF_LIGHTS = "lights"
CONF_MEASURE = "measure"
CONF_MODEL = "model"
CONF_ROOM = "room"
CONF_SCENES = "scenes"
CONF_SHADES = "shades"
CONF_SPEAKERS = "speakers"
CONF_TEST = "test"
CONF_THERMOSTATS = "thermostats"
CONF_WEATHER = "weather"
MODELS = {"1.28": "HAVELO_DIAL_128", "2.1": "HAVELO_DIAL_210"}
# option, Home Assistant domain, and how the dial adds one
KINDS = (
    (CONF_LIGHTS, "light", "add_light"),
    (CONF_SHADES, "cover", "add_shade"),
    (CONF_FANS, "fan", "add_fan"),
    (CONF_SPEAKERS, "media_player", "add_speaker"),
    (CONF_THERMOSTATS, "climate", "add_thermostat"),
    (CONF_SCENES, "scene", "add_scene"),
)

HaveloDial = cg.esphome_ns.namespace("havelo_dial").class_("HaveloDial", cg.Component)


def entity(domain):
    def check(value):
        value = cv.entity_id(value)
        if not value.startswith(domain + "."):
            raise cv.Invalid(f"This has to be a {domain}")
        return value

    return check


def devices(domain):
    return cv.ensure_list(
        {
            cv.Required(CONF_ENTITY_ID): entity(domain),
            cv.Required(CONF_NAME): cv.string_strict,
            cv.Required(CONF_ROOM): cv.string_strict,
        }
    )


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(HaveloDial),
            cv.Optional(CONF_TIME_ID): cv.use_id(time_.RealTimeClock),
            # which Elecrow CrowPanel rotary display it is, in inches
            cv.Optional(CONF_MODEL, default="1.28"): cv.one_of(*MODELS, string=True),
            # plays the dial's animations with made-up devices and logs how fast they are
            cv.Optional(CONF_MEASURE, default=False): cv.boolean,
            # for a virtual chip, which has no screen or knob
            cv.Optional(CONF_TEST, default=False): cv.boolean,
            # only with a list of devices, otherwise the dial finds it
            cv.Optional(CONF_WEATHER): entity(CONF_WEATHER),
            **{cv.Optional(option, default=[]): devices(domain) for option, domain, _ in KINDS},
        }
    ).extend(cv.COMPONENT_SCHEMA),
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for option, _, add in KINDS:
        for d in config[option]:
            cg.add(getattr(var, add)(d[CONF_ENTITY_ID], d[CONF_NAME], d[CONF_ROOM]))
    if CONF_WEATHER in config:
        cg.add(var.set_weather(config[CONF_WEATHER]))
    if CONF_TIME_ID in config:
        cg.add(var.set_time(await cg.get_variable(config[CONF_TIME_ID])))
        # ESPHome ignores Home Assistant's time zone when the configuration has one, even if it's only to start with
        cg.add_define("USE_HOMEASSISTANT_TIMEZONE")
    if config[CONF_TEST] or not any(config[option] for option, _, _ in KINDS):
        cg.add_define("USE_API_USER_DEFINED_ACTIONS")
        cg.add_define("USE_API_CUSTOM_SERVICES")
    cg.add_define("USE_API_HOMEASSISTANT_SERVICES")
    cg.add_define("USE_API_HOMEASSISTANT_STATES")
    # Home Assistant answers each action, so a refusal shows right away
    cg.add_define("USE_API_HOMEASSISTANT_ACTION_RESPONSES")
    cg.add_define("USE_API_HOMEASSISTANT_ACTION_RESPONSES_ERRORS")

    cg.add_define(MODELS[config[CONF_MODEL]])
    if config[CONF_MEASURE]:
        cg.add_define("HAVELO_MEASURE")

    root = Path(__file__).resolve().parents[3]
    if CORE.is_host:
        cg.add_build_flag(f"-I{root / 'core'}")
        cg.add_build_flag(f"-I{root / 'sim'}")
        for flag in subprocess.check_output(["sdl2-config", "--cflags", "--libs"], text=True).split():
            cg.add_build_flag(flag)
        cg.add_build_flag("-lz")
    if CORE.is_esp32:
        from esphome.components import esp32

        for name in ("esp_lcd", "esp_driver_i2c", "esp_driver_ledc", "esp_driver_pcnt", "esp_driver_rmt"):
            esp32.include_builtin_idf_component(name)
        if config[CONF_MODEL] == "2.1":
            esp32.add_idf_sdkconfig_option("CONFIG_HAVELO_SHARP", 2)
        else:
            esp32.add_idf_component(name="espressif/esp_lcd_gc9a01", ref="2.0.4")
        esp32.add_idf_component(name="core", path=str(root / "core"))
        if config[CONF_TEST]:
            cg.add_define("HAVELO_TEST")
            # ESPHome's virtual network card expects names that only the first ESP32 has
            cg.add_build_flag("-Demac_rmii_clock_mode_t=int")
            cg.add_build_flag("-DEMAC_CLK_EXT_IN=0")
