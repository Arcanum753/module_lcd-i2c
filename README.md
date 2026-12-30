# module_lcd-i2c

Опциональный модуль управления HD44780-совместимым LCD-дисплеем по I2C для [EspModular-Core](https://github.com/Arcanum753/EspModular-Core): до 4 строк, подсветка, маски даты/времени и перерисовка раз в секунду.
/ Optional HD44780-compatible I2C character LCD module for EspModular-Core: up to 4 lines, backlight, date/time masks and 1-second redraw.

## Features

- Controls an I2C character LCD via `LiquidCrystal_I2C` (`LCD_I2C_SDA/SCL`).
- Limits: up to 4 rows, 40 characters per line.
- Expands `date`/`time` masks in display lines using `core_sys.timeNow()` and `core_sys.timeValid()`.
- Backlight can be toggled without reboot.
- Default I2C pins: ESP32 SDA=21/SCL=22, ESP8266 SDA=4/SCL=5; default address `0x27`.
- Platforms: ESP8266 and ESP32.
- Environment examples: `esp32-lcd-i2c`, `esp8266-lcd-i2c`.

## Resources (`core_state`)

Does not publish `core_state` resources.

## Configuration

`/config_lcd-i2c.json`:

| Field | Description |
|---|---|
| `i2cAddr` | I2C address of the LCD backpack (JSON default `39` = `0x27`) |
| `cols` | Number of columns |
| `rows` | Number of rows (up to 4) |
| `backlight` | Backlight enabled |
| `display_lines` | Array of display line templates (date/time masks supported) |

Saving is performed by the web handlers (`save_config`, `save_content`).

## Web & Terminal

Web pages: `lcd-i2c.html`, `lcd-i2c2.html` (`web/_menu.html`).

HTTP endpoints:

- `GET /lcd-i2c/info` — configuration and status;
- `POST /lcd-i2c/save_config` — save display configuration;
- `POST /lcd-i2c/save_content` — save display lines;
- `GET /lcd-i2c/sysinfo` — system time/date data;
- `POST /lcd-i2c/backlight` — toggle backlight;
- `GET /lcd-i2c/ver` — module version.

Terminal: no dedicated commands.

## Installation

1. Clone this repository into `src/module_lcd-i2c` (or run `python python/fetch_modules.py --env esp32-lcd-i2c`).
2. Add `+<module_lcd-i2c/>` to the target env `src_filter`.
3. Add `src/module_lcd-i2c/module_lcd-i2c.ini` to `extra_configs` in `platformio.ini`.
4. Build the env; the module is registered via `[registry]`.

```bash
pio run -e esp32-lcd-i2c
pio run -e esp8266-lcd-i2c
```

See [`AGENTS.md`](AGENTS.md) for details.

## License / Лицензия

[MIT License](LICENSE) — распространяется в виде **«как есть» (as-is)** без гарантий и ответственности автора. При использовании в производных проектах приветствуется ссылка на репозиторий и автора: **Фарсиев Ш. А. (псевдоним — Самуил Германович Арканум, [Arcanum753](https://github.com/Arcanum753))**.
