#include <esp_err.h>
#include <esp_log.h>
#include <nvs_flash.h>
#include <esp_matter.h>
#include <esp_matter_console.h>

static const char *TAG = "cradle_occupancy";

extern "C" void app_main()
{
    // 1. 初始化 NVS
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    // 2. 初始化 Matter 节点
    node::config_t node_config;
    node_t *node = node::create(&node_config, NULL, NULL);

    // 3. 创建 Occupancy Sensor（人体存在传感器）端点 Endpoint
    endpoint::occupancy_sensor::config_t sensor_config;
    endpoint_t *endpoint = endpoint::occupancy_sensor::create(node, &sensor_config, ENDPOINT_FLAG_NONE, NULL);

    if (endpoint == NULL) {
        ESP_LOGE(TAG, "Failed to create occupancy sensor endpoint!");
        return;
    }

    ESP_LOGI(TAG, "Cradle Occupancy Sensor Endpoint Created Successfully!");

    // 4. 启动 Matter SDK
    esp_matter::start(NULL);
}
