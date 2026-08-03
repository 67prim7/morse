# Hardware specification

- Seeed Studio XIAO ESP32-C6 - [Getting Started Guide](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/)
- Adapter module I2C to LCD Display - PCF8574T (address 0x27, confirmed via I2C bus scan)
- LCD Display (16x2)

# Wiring

## ESP Wiring

All three buttons are wired with the button's other leg to GND; each GPIO uses its internal pull-up, so a press reads as a falling edge. The LED has a current-limiting resistor in series between the GPIO and the LED anode, with the cathode to GND.

| ESP Pin     | Device                                                          | Pin     |
| ----------- | --------------------------------------------------------------- | ------- |
| D1 (GPIO1)  | Key button                                                      | one leg |
| D2 (GPIO2)  | Backspace button                                                | one leg |
| D3 (GPIO21) | Word-space button                                               | one leg |
| D6 (GPIO16) | LED (via resistor)                                              | anode   |
| D4 (GPIO22) | PCF8574 I2C/LCD adapter                                         | SDA     |
| D5 (GPIO23) | PCF8574 I2C/LCD adapter                                         | SCL     |
| 3V3         | PCF8574 I2C/LCD adapter                                         | VCC     |
| GND         | PCF8574 I2C/LCD adapter, all 3 buttons' other legs, LED cathode | GND     |
