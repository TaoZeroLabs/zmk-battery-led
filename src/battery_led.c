#include <zephyr/kernel.h>
#include <zephyr/drivers/gpio.h>
#include <zmk/battery.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>

#define LED_NODE DT_ALIAS(led0)
#if !DT_NODE_HAS_STATUS(LED_NODE, okay)
#error "led0 alias not found: see the note about the LED alias"
#endif

#define ON_MS 150
#define OFF_MS 250

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(LED_NODE, gpios);

static struct k_work_delayable blink_work;
static struct k_work_delayable boot_work;
static uint8_t blinks_left;
static bool led_on;
static int64_t last_blink_ms;

static void blink_handler(struct k_work *work) {
    if (led_on) {
        gpio_pin_set_dt(&led, 0);
        led_on = false;
        if (blinks_left) {
            k_work_schedule(&blink_work, K_MSEC(OFF_MS));
        }
    } else if (blinks_left) {
        gpio_pin_set_dt(&led, 1);
        led_on = true;
        blinks_left--;
        k_work_schedule(&blink_work, K_MSEC(ON_MS));
    }
}

static uint8_t blinks_for(uint8_t soc) {
    if (soc >= 75) return 1;
    if (soc >= 50) return 2;
    if (soc >= 25) return 3;
    return 4;
}

static void start_blinks(void) {
    if (blinks_left || led_on) {
        return; // already blinking
    }
    blinks_left = blinks_for(zmk_battery_state_of_charge());
    last_blink_ms = k_uptime_get();
    k_work_schedule(&blink_work, K_NO_WAIT);
}

static void boot_handler(struct k_work *work) {
    start_blinks();
}

static int activity_listener(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    if (!ev || ev->state != ZMK_ACTIVITY_ACTIVE) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    int64_t gap_ms = (int64_t)CONFIG_BATTERY_LED_WAKE_GAP_MINUTES * 60 * 1000;
    if (k_uptime_get() - last_blink_ms >= gap_ms) {
        start_blinks();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(battery_led, activity_listener);
ZMK_SUBSCRIPTION(battery_led, zmk_activity_state_changed);

static int battery_led_init(void) {
    if (!gpio_is_ready_dt(&led)) {
        return -ENODEV;
    }
    gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    k_work_init_delayable(&blink_work, blink_handler);
    k_work_init_delayable(&boot_work, boot_handler);
    k_work_schedule(&boot_work, K_MSEC(CONFIG_BATTERY_LED_BOOT_DELAY_MS));
    return 0;
}

SYS_INIT(battery_led_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
