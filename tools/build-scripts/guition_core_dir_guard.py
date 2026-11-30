# tools/build-scripts/guition_core_dir_guard.py
#
# Pre-build guard for the Guition JC8048W550 envs.
#
# These envs set `custom_sdkconfig`, which makes pioarduino recompile the
# Arduino ESP-IDF libraries INTO the PlatformIO core's shared
# framework-arduinoespressif32-libs package. Building them in the default core
# (~/.platformio) would swap the libraries under every other env and checkout
# (the Waveshare builds reinstall the framework on each switch). Guition builds
# therefore need their own core directory, e.g.:
#
#   PLATFORMIO_CORE_DIR=~/.platformio-guition pio run -e guition-jc8048w550-mock
#
# It also removes a stale generated sdkconfig.<env>: pioarduino does not
# regenerate it when `custom_sdkconfig` changes, and ESP-IDF keeps an existing
# sdkconfig over new defaults, so changed options would be silently ignored.

Import("env")
import hashlib
import os

core_dir = os.path.realpath(env.subst("$PROJECT_CORE_DIR"))
default_core_dir = os.path.realpath(os.path.expanduser("~/.platformio"))

if core_dir == default_core_dir:
    print(
        "\n*** Guition JC8048W550 envs must not build in the default PlatformIO core ***\n"
        "They recompile the shared Arduino framework libraries (custom_sdkconfig).\n"
        "Build with a separate core directory instead, for example:\n\n"
        "    PLATFORMIO_CORE_DIR=~/.platformio-guition pio run -e %s\n\n"
        "See docs/DEVELOPMENT.md (Guition section).\n" % env["PIOENV"]
    )
    env.Exit(1)


def custom_sdkconfig_hash():
    # Same fingerprint pioarduino writes as "# TASMOTA__<hash>" into sdkconfig.defaults.
    options = env.GetProjectOption("custom_sdkconfig", "")
    mcu = env.BoardConfig().get("build.mcu", "esp32")
    return hashlib.md5((options.strip() + mcu).encode("utf-8")).hexdigest()[:16]


project_dir = env.subst("$PROJECT_DIR")
defaults_path = os.path.join(project_dir, "sdkconfig.defaults")
env_sdkconfig_path = os.path.join(project_dir, "sdkconfig." + env["PIOENV"])

if os.path.isfile(env_sdkconfig_path):
    recorded_hash = ""
    if os.path.isfile(defaults_path):
        with open(defaults_path) as defaults_file:
            first_line = defaults_file.readline()
        if first_line.startswith("# TASMOTA__"):
            recorded_hash = first_line.split("__", 1)[1].strip()
    if recorded_hash != custom_sdkconfig_hash():
        print("custom_sdkconfig changed: removing stale %s" % os.path.basename(env_sdkconfig_path))
        os.remove(env_sdkconfig_path)
