idf_component_register(
    SRCS "dht.c"
    INCLUDE_DIRS "."
    REQUIRES driver freertos log esp-idf-lib__esp_idf_lib_helpers
)
