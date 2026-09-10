if(CONFIG_ENABLE_CHIP_SHELL)
    set(CONSOLE_COMPONENT esp_matter_console)
else()
    set(CONSOLE_COMPONENT "")
endif()

idf_component_register(
    SRC_DIRS "."
    PRIV_INCLUDE_DIRS "." "${ESP_MATTER_PATH}/examples/common/utils"
    PRIV_REQUIRES
        esp_matter
        ${CONSOLE_COMPONENT}
)