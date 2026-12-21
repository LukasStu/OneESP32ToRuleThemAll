This project aims to provide all kinds of useful features for your Home Assistant instance using a single ESP32 board.

## Features:

  - SmartMeter readings via optical sensor [https://amzn.eu/d/1a28LBy]
  - WaterMeter readings via [https://amzn.eu/d/8Rx0UVJ]
  - Controlling a Tecalor THZ 504 (or other Tecalor | Stiebel Eltron heat pumps) via CAN  [https://amzn.eu/d/5nJJK3r]

## Prerequisites:

  - A working Home Assistant installation [https://www.home-assistant.io/]
  - ESPHome AddOn installed [https://www.home-assistant.io/integrations/esphome/]

## HowTo:

1. navigate to your esphome folder
2. clone the repo (git clone https://github.com/kr0ner/OneESP32ToRuleThemAll.git)
3. copy or symlink OneESP32ToRuleThemAll/esp32-poe-technik.yaml to your esphome folder
4. change board type if needed
5. comment out packages you don't want/need
6. add Wifi if necessary
7. change pins for SPI/CAN if needed
8. provide HA entities for temperature and humidity

CAN write commands are queued and processed one at a time every 50 ms, independently of the read-request queue.
After each write is sent, the corresponding value is requested again after 10 seconds.
Numeric settings are encoded according to their property type; the UI step does not determine the CAN scale.

## Add new readings from heat pump / adopt to your device

1. Navigate through the menu of the display, mounted to your heat pump
2. Try to match the values (e.g. 237) to the values you see in the display (23.7°)
3. Use the existing templates to add new sensors
4. Add the newly added ids along with their types to property.h
5. Guard the newly added ids with e.g. #if defined(THZ_5_5_ECO) ... #endif to express that it was tested with that version once it is confirmed for the others, the guards can be removed
6. Add the entities to the respective yaml and use the already existing templates. For config values that can be set, use the wp_number.yaml. For sensors that are updated automatically chose the template that fits best.
7. profit

The temperature and generic sensor templates accept an optional `display_name` to set the entity name independently of the property and internal ID.

For WPL13ACS Classic, numeric sensors other than the daily energy counters request updates at the fast interval (30 seconds in `esphome-web-42e010.yaml`). Daily energy counters retain their five-minute schedule. Requests are queued, so actual updates depend on CAN responses and queue load.
`STATUS_4E6A`, `STATUS_4E7E`, and `STATUS_0692` record raw manager values on startup, at the fast update interval, and when manager messages are received. Their operating-mode meanings are not yet confirmed.
`STATUS_4E6A` also publishes provisional binary sensors for bit 5 (heating), bit 6 (DHW), and bit 3 (defrost). These interpretations are hypotheses from one CAN log, not manufacturer-confirmed mappings; a cooling bit has not been identified.
The WPL13ACS Classic room-influence sensor requests the value from the FET on startup and at the fast update interval; it does not change the setting.
The WPL13ACS Classic exposes `AUSLEGUNGSTEMPERATUR` (Kessel `0x0665`, °C) and `WAERMEBEDARF` (Kessel `0x0666`, kW) as non-optimistic number controls. A display-to-Kessel CAN log shows writes in tenths and matching display readback; writes and readback from the ESP still require testing on the installation. The controls request the value on startup and after writing, and do not assume the write was accepted. Their limits follow the WPM 3 commissioning table: -20 to 0 °C and 5 to 20 kW. Verify the values at the WPM after the first changes; these commissioning parameters affect heat-pump operation and efficiency.
The WPL13ACS Classic compressor-start counter requests properties `0x071C` and `0x071D` from the IWS on startup and at the fast update interval. These IDs were observed in display traffic (`0x100`) with values 10 and 342, matching a displayed count of 10,342; direct responses to the ESP are still to be verified. The counter combines them as `VERDICHTER_STARTS_K * 1000 + VERDICHTER_STARTS`. The same property IDs are also used by the generic configuration, but their availability there has not been verified.
IWS property testing on the WPL13ACS Classic has covered `0x0600`–`0x06FF`, `0x0700`–`0x0721`, and the individual IDs `0x0748` and `0x074F`. The `0x071C` and `0x071D` counters were queried separately from the sweep. The available log of the latest sweep ends before completion, so the remaining IDs in `0x0722`–`0x07FF` cannot be considered tested, except for `0x0748` and `0x074F`. Most probe replies contained raw value `0x8000`; a reply alone does not establish a valid measurement. No electrical active-power property was confirmed.

The heating-curve slope is requested from the FET as a read-only experimental sensor. The first Mo-Su heating-program time slot is requested from the Kessel for testing; its availability and encoding on this device are not yet confirmed.
Identifiers observed in the WPL13 CAN log without a verified meaning are listed as `UNKNOWN_<hex ID>` in `property.h`. Their values remain unsigned raw values; an identifier alone does not establish a sensor, unit, or writable setting. Existing named properties and their types are retained when used by the configurations or code, even if they did not occur in that log.

## Troubleshooting
### You are not able to control your heat pump
 --> Increase the log level and try to find out which CAN identifiers to use. Also check the forum and communciation.h

### You get garbage values for certain sensors
 --> There is no offical description of the IDs available. Everything is somewhat trial-and-error. 
     Also there are many differences between the different heat pumps. Play around with the display and try to find out
     the correct IDs.



Heavily inspired by this post in HA community forum:

https://community.home-assistant.io/t/configured-my-esphome-with-mcp2515-can-bus-for-stiebel-eltron-heating-pump/366053

and

https://github.com/bullitt186/ha-stiebel-control

special thanks to [@hovhannes85](https://github.com/hovhannes85)

### Useful links
https://www.stiebel-eltron.de/content/dam/ste/cdbassets/historic/bedienungs-_u_installationsanleitungen/ISG_Modbus__b89c1c53-6d34-4243-a630-b42cf0633361.pdf
