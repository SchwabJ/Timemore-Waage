idf_component_register(SRCS main.cpp INCLUDE_DIRS ../.. REQUIRES arduino mdns esp_http_server esp_pm esp_wifi nvs_flash bt app_update espcoredump)
target_compile_options(${COMPONENT_LIB} PRIVATE -w)
# Ohne den Komponentenverwalter kennt der Arduino-Kern mdns nicht von selbst.
idf_component_get_property(a arduino COMPONENT_LIB)
idf_component_get_property(m mdns COMPONENT_LIB)
target_link_libraries(${a} PUBLIC ${m})
