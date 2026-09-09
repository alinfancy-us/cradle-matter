#include <esp_err.h>
#include <esp_log.h>
#include <nvs_flash.h>

#include <esp_matter.h>
#include <esp_matter_console.h>
#include <esp_matter_ota.h>

#include <driver/gpio.h>
#include <driver/uart.h>

static const char *TAG = "CRADLE_MATTER";

using namespace esp_matter;
using namespace esp_matter::cluster;
using namespace chip::app::Clusters;

// HLK-LD2410 UART 引脚配置 (根据你的硬件 PCB 引脚自行调整)
#define LD2410_UART_NUM       UART_NUM_1
#define LD2410_UART_TX_PIN    (GPIO_NUM_4)
#define LD2410_UART_RX_PIN    (GPIO_NUM_5)
#define LD2410_BUF_SIZE       (256)

// 保存 Occupancy Sensor 的 Endpoint ID
static uint16_t occupancy_endpoint_id = 0;

/**
 * @brief 初始化 HLK-LD2410 UART 串口
 */
static void ld2410_uart_init(void) {
    const uart_config_t uart_config = {
        .baud_rate = 256000, // LD2410 默认波特率 256000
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
 * @brief 更新 Matter Occupancy 属性状态
 * @param occupied true: 有人, false: 无人
 */
static void update_occupancy_attribute(bool occupied) {
    uint8_t occupancy_value = occupied ? 1 : 0;
    
    // 获取 Occupancy Sensing Cluster 上的 Occupancy 属性并更新
    attribute_t *attribute = attribute::get(
        occupancy_endpoint_id,
        OccupancySensing::Id,
        OccupancySensing::Attributes::Occupancy::Id
    );

    if (attribute) {
        esp_matter_attr_val_t val = esp_matter_uint8(occupancy_value);
        attribute::update(occupancy_endpoint_id, OccupancySensing::Id, OccupancySensing::Attributes::Occupancy::Id, &val);
        ESP_LOGI(TAG, "Occupancy state updated to: %s", occupied ? "Occupied" : "Unoccupied");
    }
}

/**
 * @brief 雷达数据解析任务
 */
static void ld2410_task(void *pvParameters) {
    uint8_t data[LD2410_BUF_SIZE];
    bool last_state = false;

    while (1) {
        int len = uart_read_bytes(LD2410_UART_NUM, data, LD2410_BUF_SIZE - 1, pdMS_TO_TICKS(100));
        if (len > 0) {
            // 解析 LD2410 数据帧 (报头 0xF4 0xF3 0xF2 0xF1)
            for (int i = 0; i < len - 8; i++) {
                if (data[i] == 0xF4 && data[i+1] == 0xF3 && data[i+2] == 0xF2 && data[i+3] == 0xF1) {
                    // 检查目标状态位 (字节 8: 0x00 无人, 0x01 运动, 0x02 微动, 0x03 运动+微动)
                    uint8_t target_state = data[i + 8];
                    bool current_state = (target_state != 0x00);

                    if (current_state != last_state) {
                        last_state = current_state;
                        update_occupancy_attribute(current_state);
                    }
                    break;
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

extern "C" void app_main(void) {
    // 1. 初始化 NVS (Matter 存储节点配网与密钥必需)
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    // 2. 创建 Matter 节点
    node::config_t node_config;
    node_t *node = node::create(&node_config, NULL, NULL);

    // 3. 创建 Occupancy Sensor 端点 (Endpoint)
    endpoint::occupancy_sensor::config_t occupancy_config;
    endpoint_t *endpoint = endpoint::occupancy_sensor::create(node, &occupancy_config, ENDPOINT_FLAG_NONE, NULL);
    
    if (endpoint) {
        occupancy_endpoint_id = endpoint::get_id(endpoint);
        ESP_LOGI(TAG, "Occupancy Sensor Endpoint created with ID: %d", occupancy_endpoint_id);
    }

    // 4. 启动 ESP-Matter
    esp_matter::start(NULL);

    // 5. 初始化 HLK-LD2410 硬件串口并启动监听任务
    ld2410_uart_init();
    xTaskCreate(ld2410_task, "ld2410_task", 4096, NULL, 5, NULL);
}