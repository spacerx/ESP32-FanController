
idf_component_register(
    SRCS
        "app_main.cpp"
    INCLUDE_DIRS
        "."
    REQUIRES
        app
        wifi_service
        matter_service
        log
)
