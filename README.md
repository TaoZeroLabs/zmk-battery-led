# zmk-battery-led

ZMK module that blinks the nice!nano blue LED to show battery level on boot,
deep-sleep wake, and idle wake (rate limited).

Blinks: 75-100% = 1, 50-75% = 2, 25-50% = 3, below 25% = 4.
