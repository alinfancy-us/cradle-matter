idf_component_register(
    SRC_DIRS "."
    PRIV_INCLUDE_DIRS "." "${ESP_MATTER_PATH}/examples/common/utils"
    PRIV_REQUIRES 
        esp_matter
        esp_matter_console
)