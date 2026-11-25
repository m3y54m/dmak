#include "dmak_role.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define APPEARANCE_MOUSE 0x03C2

/* Standard 3-button + wheel relative mouse, no report ID (boot compatible). */
static const uint8_t report_map[] = {
    0x05, 0x01,       // Usage Page (Generic Desktop)
    0x09, 0x02,       // Usage (Mouse)
    0xA1, 0x01,       // Collection (Application)
    0x09, 0x01,       //   Usage (Pointer)
    0xA1, 0x00,       //   Collection (Physical)
    0x05, 0x09,       //     Usage Page (Button)
    0x19, 0x01,       //     Usage Minimum (Button 1)
    0x29, 0x03,       //     Usage Maximum (Button 3)
    0x15, 0x00,       //     Logical Minimum (0)
    0x25, 0x01,       //     Logical Maximum (1)
    0x95, 0x03,       //     Report Count (3)
    0x75, 0x01,       //     Report Size (1)
    0x81, 0x02,       //     Input (Data,Var,Abs)
    0x95, 0x01,       //     Report Count (1)
    0x75, 0x05,       //     Report Size (5)
    0x81, 0x03,       //     Input (Const,Var,Abs)
    0x05, 0x01,       //     Usage Page (Generic Desktop)
    0x09, 0x30,       //     Usage (X)
    0x09, 0x31,       //     Usage (Y)
    0x09, 0x38,       //     Usage (Wheel)
    0x15, 0x81,       //     Logical Minimum (-127)
    0x25, 0x7F,       //     Logical Maximum (127)
    0x75, 0x08,       //     Report Size (8)
    0x95, 0x03,       //     Report Count (3)
    0x81, 0x06,       //     Input (Data,Var,Rel)
    0xC0,             //   End Collection
    0xC0,             // End Collection
};

static void send_move(esp_hidd_dev_t *dev, int8_t dx)
{
    uint8_t report[4] = {0, (uint8_t)dx, 0, 0};
    esp_hidd_dev_input_set(dev, 0, 0, report, sizeof(report));
}

/* +1 px then -1 px: the cursor ends up where it started. */
static void activity(esp_hidd_dev_t *dev)
{
    send_move(dev, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    send_move(dev, -1);
}

const dmak_role_t dmak_role = {
    .report_map = report_map,
    .report_map_len = sizeof(report_map),
    .appearance = APPEARANCE_MOUSE,
    .activity = activity,
};
