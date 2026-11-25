#include "dmak_role.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define APPEARANCE_KEYBOARD 0x03C1
#define KEYBOARD_REPORT_ID  1

/* Standard 104-key keyboard: modifiers, reserved byte, 6 key slots, LED output. */
static const uint8_t report_map[] = {
    0x05, 0x01,       // Usage Page (Generic Desktop)
    0x09, 0x06,       // Usage (Keyboard)
    0xA1, 0x01,       // Collection (Application)
    0x85, KEYBOARD_REPORT_ID, //   Report ID
    0x05, 0x07,       //   Usage Page (Keyboard/Keypad)
    0x19, 0xE0,       //   Usage Minimum (Left Control)
    0x29, 0xE7,       //   Usage Maximum (Right GUI)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x01,       //   Logical Maximum (1)
    0x75, 0x01,       //   Report Size (1)
    0x95, 0x08,       //   Report Count (8)
    0x81, 0x02,       //   Input (Data,Var,Abs)
    0x95, 0x01,       //   Report Count (1)
    0x75, 0x08,       //   Report Size (8)
    0x81, 0x01,       //   Input (Const)
    0x95, 0x05,       //   Report Count (5)
    0x75, 0x01,       //   Report Size (1)
    0x05, 0x08,       //   Usage Page (LEDs)
    0x19, 0x01,       //   Usage Minimum (Num Lock)
    0x29, 0x05,       //   Usage Maximum (Kana)
    0x91, 0x02,       //   Output (Data,Var,Abs)
    0x95, 0x01,       //   Report Count (1)
    0x75, 0x03,       //   Report Size (3)
    0x91, 0x01,       //   Output (Const)
    0x95, 0x06,       //   Report Count (6)
    0x75, 0x08,       //   Report Size (8)
    0x15, 0x00,       //   Logical Minimum (0)
    0x25, 0x73,       //   Logical Maximum (0x73, F24)
    0x05, 0x07,       //   Usage Page (Keyboard/Keypad)
    0x19, 0x00,       //   Usage Minimum (0)
    0x29, 0x73,       //   Usage Maximum (0x73)
    0x81, 0x00,       //   Input (Data,Array)
    0xC0,             // End Collection
};

static void send_key(esp_hidd_dev_t *dev, uint8_t usage)
{
    uint8_t report[8] = {0};
    report[2] = usage;
    esp_hidd_dev_input_set(dev, 0, KEYBOARD_REPORT_ID, report, sizeof(report));
}

static void activity(esp_hidd_dev_t *dev)
{
    send_key(dev, CONFIG_DMAK_KEY_USAGE);
    vTaskDelay(pdMS_TO_TICKS(40));
    send_key(dev, 0);
}

const dmak_role_t dmak_role = {
    .report_map = report_map,
    .report_map_len = sizeof(report_map),
    .appearance = APPEARANCE_KEYBOARD,
    .activity = activity,
};
