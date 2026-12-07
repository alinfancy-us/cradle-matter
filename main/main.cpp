#include <esp_err.h>
#include <esp_log.h>
#include <nvs_flash.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#if CONFIG_ENABLE_CHIP_SHELL
#include <esp_matter_console.h>
#endif

#include <esp_matter.h>
#include <esp_matter_ota.h>

#include <driver/gpio.h>
#include <driver/uart.h>
#include <string.h>

static const char *TAG = "CRADLE_MATTER";

using namespace esp_matter;
using namespace esp_matter::cluster;
using namespace chip::app::Clusters;

// HLK-LD2410 UART GPIO configuration
// Schematic v2.1: GPIO4 = LD_TX (radar output) -> MCU RX; GPIO5 = LD_RX (radar input) <- MCU TX
#define LD2410_UART_NUM       UART_NUM_1
#define LD2410_UART_TX_PIN    (GPIO_NUM_5)
#define LD2410_UART_RX_PIN    (GPIO_NUM_4)
#define LD2410_BUF_SIZE       (512)

// LD2410 factory default is 256000, but the ESPHome demo on this board used
// 115200 and the radar may have persisted that setting. Use 115200 to match
// the known-working demo; change to 256000 if the radar was factory-reset.
#define LD2410_BAUD_RATE      (115200)

// Cradle occupancy detection parameters
#define CRADLE_DISTANCE_FILTER_ENABLE 1       // 1: Enable distance filtering, 0: Rely on radar state only
#define CRADLE_MAX_DISTANCE_CM        100     // Maximum effective distance for cradle (cm). Targets beyond this are ignored.
#define CRADLE_UNOCCUPIED_DELAY_MS    5000    // Unoccupied debounce delay (ms). Keeps occupied state for 5s of no target.

// Cradle PCB v2.1 USER1 button (GPIO14) for Factory Reset (press & hold for 5 seconds)
#define USER_BUTTON_GPIO              (GPIO_NUM_14)

// Occupancy sensor endpoint ID
static uint16_t occupancy_endpoint_id = 0;

/**
 * @brief Initialize HLK-LD2410 UART interface
 */
static void ld2410_uart_init(void) {
    const uart_config_t uart_config = {
        .baud_rate = LD2410_BAUD_RATE,
        .data_bits = UART_DATA_8_BITS,
        .parity    = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(LD2410_UART_NUM, LD2410_BUF_SIZE * 2, 0, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(LD2410_UART_NUM, &uart_config));
    ESP_ERROR_CHECK(uart_set_pin(LD2410_UART_NUM, LD2410_UART_TX_PIN, LD2410_UART_RX_PIN, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

/**
 * @brief Update Matter Occupancy attribute value
 * @param occupied true: target detected in cradle, false: unoccupied
 */
static void update_occupancy_attribute(bool occupied) {
    if (occupancy_endpoint_id == 0) {
        ESP_LOGW(TAG, "Occupancy endpoint ID is not initialized yet");
        return;
    }

    // In Matter specification, Occupancy is a Bitmap8 attribute (Bit 0 indicates occupied)
    uint8_t occupancy_value = occupied ? 1 : 0;
    esp_matter_attr_val_t val = esp_matter_bitmap8(occupancy_value);

    // Acquire ChipStack lock for thread-safe access from external tasks
    esp_matter::lock::ScopedChipStackLock lock(portMAX_DELAY);

    attribute_t *attribute = attribute::get(
        occupancy_endpoint_id,
        OccupancySensing::Id,
        OccupancySensing::Attributes::Occupancy::Id
    );

    if (attribute) {
        esp_err_t err = attribute::update(
            occupancy_endpoint_id,
            OccupancySensing::Id,
            OccupancySensing::Attributes::Occupancy::Id,
            &val
        );
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "Occupancy state updated to: %s", occupied ? "Occupied (In Cradle)" : "Unoccupied");
        } else {
            ESP_LOGE(TAG, "Failed to update occupancy attribute: %d", err);
        }
    } else {
        ESP_LOGE(TAG, "Occupancy attribute not found on endpoint %d", occupancy_endpoint_id);
    }
}

/**
 * @brief Parse HLK-LD2410 report frame and evaluate cradle occupancy
 * @param frame Pointer to start of frame (0xF4 0xF3 0xF2 0xF1)
 * @param frame_len Total frame length in bytes
 * @param out_occupied Output parameter indicating if cradle is occupied
 * @return true if frame parsed successfully, false on invalid format
 */
static bool ld2410_parse_frame(const uint8_t *frame, uint16_t frame_len, bool *out_occupied) {
    // Minimum frame length: 4(header) + 2(len) + 13(payload) + 4(tail) = 23 bytes
    if (frame_len < 23) {
        return false;
    }

    // Validate payload type (0x02: basic mode, 0x01: engineering mode) and head (0xAA)
    uint8_t data_type = frame[6];
    uint8_t head = frame[7];
    if ((data_type != 0x01 && data_type != 0x02) || head != 0xAA) {
        return false;
    }

    // Target state (offset 8): 0x00 No target, 0x01 Moving, 0x02 Stationary, 0x03 Combined
    uint8_t target_state = frame[8];
    if (target_state == 0x00) {
        *out_occupied = false;
        return true;
    }

    // Extract target distance in cm
    uint16_t move_dist = (uint16_t)(frame[9] | (frame[10] << 8));
    uint16_t still_dist = (uint16_t)(frame[12] | (frame[13] << 8));
    uint16_t detect_dist = (uint16_t)(frame[15] | (frame[16] << 8));

#if CRADLE_DISTANCE_FILTER_ENABLE
    uint16_t target_dist = 0;
    if (target_state == 0x01) {
        target_dist = move_dist;
    } else if (target_state == 0x02) {
        target_dist = still_dist;
    } else { // 0x03: Combined moving and stationary
        if (move_dist > 0 && still_dist > 0) {
            target_dist = (move_dist < still_dist) ? move_dist : still_dist;
        } else if (move_dist > 0) {
            target_dist = move_dist;
        } else {
            target_dist = still_dist;
        }
    }
    if (target_dist == 0) {
        target_dist = detect_dist;
    }

    // Distance filter: target must be within cradle boundaries
    if (target_dist > 0 && target_dist <= CRADLE_MAX_DISTANCE_CM) {
        *out_occupied = true;
    } else {
        *out_occupied = false;
    }
#else
    *out_occupied = true;
#endif

    return true;
}

/**
 * @brief Radar data stream parser task using sliding buffer
 */
static void ld2410_task(void *pvParameters) {
    uint8_t rx_buf[LD2410_BUF_SIZE];
    uint16_t rx_len = 0;

    bool current_matter_state = false;
    uint32_t last_occupied_timestamp_ms = 0;
    bool has_initial_update = false;

    while (1) {
        int read_len = uart_read_bytes(
            LD2410_UART_NUM,
            rx_buf + rx_len,
            sizeof(rx_buf) - rx_len,
            pdMS_TO_TICKS(50)
        );

        if (read_len > 0) {
            rx_len += read_len;
        }

        uint32_t now_ms = esp_log_timestamp();

        // Process frames in sliding buffer
        while (rx_len >= 4) {
            // 1. Search for frame header: 0xF4 0xF3 0xF2 0xF1
            if (rx_buf[0] != 0xF4 || rx_buf[1] != 0xF3 || rx_buf[2] != 0xF2 || rx_buf[3] != 0xF1) {
                uint16_t next_idx = 1;
                while (next_idx < rx_len && rx_buf[next_idx] != 0xF4) {
                    next_idx++;
                }
                memmove(rx_buf, rx_buf + next_idx, rx_len - next_idx);
                rx_len -= next_idx;
                continue;
            }

            // 2. Header found, verify length field (2 bytes Little-Endian)
            if (rx_len < 6) {
                break; // Incomplete length field, wait for more data
            }

            uint16_t data_len = (uint16_t)(rx_buf[4] | (rx_buf[5] << 8));
            if (data_len < 10 || data_len > 128) {
                // Invalid data length, false header detection; discard 1 byte and resync
                memmove(rx_buf, rx_buf + 1, rx_len - 1);
                rx_len -= 1;
                continue;
            }

            uint16_t total_frame_len = 4 + 2 + data_len + 4; // header(4) + len(2) + payload(data_len) + tail(4)
            if (rx_len < total_frame_len) {
                break; // Incomplete frame, wait for more data
            }

            // 3. Verify frame tail: 0xF8 0xF7 0xF6 0xF5
            uint16_t tail_offset = total_frame_len - 4;
            if (rx_buf[tail_offset] == 0xF8 &&
                rx_buf[tail_offset + 1] == 0xF7 &&
                rx_buf[tail_offset + 2] == 0xF6 &&
                rx_buf[tail_offset + 3] == 0xF5) {

                bool instant_occupied = false;
                if (ld2410_parse_frame(rx_buf, total_frame_len, &instant_occupied)) {
                    if (instant_occupied) {
                        last_occupied_timestamp_ms = now_ms;
                        if (!current_matter_state || !has_initial_update) {
                            current_matter_state = true;
                            has_initial_update = true;
                            update_occupancy_attribute(true);
                        }
                    } else {
                        // Target not detected in cradle; evaluate debounce timeout
                        if (current_matter_state) {
                            if (now_ms - last_occupied_timestamp_ms >= CRADLE_UNOCCUPIED_DELAY_MS) {
                                current_matter_state = false;
                                update_occupancy_attribute(false);
                            }
                        } else if (!has_initial_update) {
                            has_initial_update = true;
                            update_occupancy_attribute(false);
                        }
                    }
                }

                // Consume frame and advance buffer
                memmove(rx_buf, rx_buf + total_frame_len, rx_len - total_frame_len);
                rx_len -= total_frame_len;
            } else {
                // Tail mismatch, discard 1 byte to resync
                memmove(rx_buf, rx_buf + 1, rx_len - 1);
                rx_len -= 1;
            }
        }

        // 4. Safety timeout: if no radar frame received and currently occupied, transition after debounce
        if (current_matter_state && (now_ms - last_occupied_timestamp_ms >= CRADLE_UNOCCUPIED_DELAY_MS)) {
            current_matter_state = false;
            update_occupancy_attribute(false);
        }

        // 5. Protect against buffer overflow
        if (rx_len >= sizeof(rx_buf)) {
            rx_len = 0;
        }
    }
}

/**
 * @brief USER1 button monitor task (press and hold 5 seconds for Factory Reset)
 */
static void user_button_task(void *pvParameters) {
    gpio_config_t btn_cfg = {
        .pin_bit_mask = (1ULL << USER_BUTTON_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&btn_cfg);

    uint32_t press_start_ms = 0;
    bool is_pressed = false;

    while (1) {
        if (gpio_get_level(USER_BUTTON_GPIO) == 0) { // Active low
            if (!is_pressed) {
                is_pressed = true;
                press_start_ms = esp_log_timestamp();
            } else {
                if (esp_log_timestamp() - press_start_ms >= 5000) {
                    ESP_LOGW(TAG, "USER1 button held for 5s! Triggering Matter Factory Reset...");
                    esp_matter::factory_reset();
                    vTaskDelay(pdMS_TO_TICKS(1000));
                    esp_restart();
                }
            }
        } else {
            is_pressed = false;
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

extern "C" void app_main(void) {
    // 1. Initialize NVS (required for Matter storage, credentials, and commissioning)
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    // 2. Create Matter node
    node::config_t node_config = {};
    node_t *node = node::create(&node_config, NULL, NULL);
    if (!node) {
        ESP_LOGE(TAG, "Failed to create Matter node!");
        return;
    }

    // 3. Create Occupancy Sensor Endpoint
    endpoint::occupancy_sensor::config_t occupancy_config = {};
    // Matter 1.2+ requires at least one sensing feature flag on this cluster.
    // LD2410 is a 24GHz radar, so declare the Radar feature + sensor type.
    occupancy_config.occupancy_sensing.occupancy_sensor_type =
        chip::to_underlying(OccupancySensing::OccupancySensorTypeEnum::kRadar);
    occupancy_config.occupancy_sensing.occupancy_sensor_type_bitmap =
        chip::to_underlying(OccupancySensing::OccupancySensorTypeBitmap::kRadar);
    occupancy_config.occupancy_sensing.feature_flags =
        cluster::occupancy_sensing::feature::radar::get_id();
    endpoint_t *endpoint = endpoint::occupancy_sensor::create(node, &occupancy_config, ENDPOINT_FLAG_NONE, NULL);
    if (!endpoint) {
        ESP_LOGE(TAG, "Failed to create Occupancy Sensor endpoint!");
        return;
    }

    occupancy_endpoint_id = endpoint::get_id(endpoint);
    ESP_LOGI(TAG, "Occupancy Sensor Endpoint created with ID: %d", occupancy_endpoint_id);

    // 4. Start ESP-Matter
    err = esp_matter::start(NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start ESP-Matter: %d", err);
        return;
    }

    // 5. Initialize HLK-LD2410 UART and start radar parser task
    ld2410_uart_init();
    xTaskCreate(ld2410_task, "ld2410_task", 6144, NULL, 5, NULL);

    // 6. Start USER1 button monitor task (5s hold triggers factory reset)
    xTaskCreate(user_button_task, "button_task", 2048, NULL, 4, NULL);
}
