idf_component_register(SRCS "main.c" "don_clock_rtc.c" "don_voice_usb.c" "don_wav.c" "don_io.c" "don_wire.c" "don_display.c" "don_task_cache.c" "don_sync.c" "don_avatar.c" "don_outbox.c" "don_wifi_scan.c" "don_imu.c" "don_ble_mando.c" INCLUDE_DIRS "."
  EMBED_FILES "sfx/whip.wav" "sfx/zap.wav" "sfx/boing.wav" "sfx/duck.wav" "sfx/tada.wav"
              "sfx/pop.wav" "sfx/knocks.wav" "sfx/wind.wav" "sfx/bricks.wav" "sfx/pig.wav" "sfx/rimshot.wav" "sfx/trombone.wav"
  PRIV_REQUIRES esp_lcd espressif__esp_lcd_touch esp_event esp_http_client esp-tls esp_netif esp_wifi json mbedtls nvs_flash esp_hw_support esp_timer esp_driver_i2s esp_driver_i2c esp_driver_gpio esp_system esp_driver_usb_serial_jtag bt don_picotts)
# The installer reconfigures after creating temporary private headers.
# Make their presence part of don_io.c's compiler command so a cached
# credential-free object cannot be reused when a header appears (or vanishes).
foreach(config_file don_config.h don_phone_pairing.h)
    set(don_header "${CMAKE_CURRENT_SOURCE_DIR}/${config_file}")
    if(EXISTS "${don_header}")
        set_property(SOURCE "don_io.c" APPEND PROPERTY COMPILE_OPTIONS "-include" "${don_header}")
    endif()
endforeach()

# Keep the vendor example's IDF driver dependency when the audio player is resolved.
idf_build_get_property(build_components BUILD_COMPONENTS)
if("chmorgan__esp-audio-player" IN_LIST build_components AND "esp_driver_i2s" IN_LIST build_components)
    idf_component_get_property(AUDIO_PLAYER_LIB chmorgan__esp-audio-player COMPONENT_LIB)
    if(TARGET ${AUDIO_PLAYER_LIB})
        target_link_libraries(${AUDIO_PLAYER_LIB} PUBLIC idf::esp_driver_i2s)
    endif()
endif()
