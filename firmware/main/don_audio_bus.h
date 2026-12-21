#pragma once

#include "bsp/esp-bsp.h"
#include "driver/i2s_std.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"

/* Only used by the audio worker. Do not leave a partially initialized I2S
   channel in the global state: some BSP versions abort on the next open. */
static const audio_codec_data_if_t *don_audio_bus(void)
{
    static const audio_codec_data_if_t *shared;
    if(shared)return shared;
    if(bsp_i2c_init()!=ESP_OK||!bsp_i2c_get_handle())return NULL;
    i2s_chan_handle_t tx=NULL,rx=NULL;
    bool tx_on=false,rx_on=false;
    i2s_chan_config_t chan=I2S_CHANNEL_DEFAULT_CONFIG(CONFIG_BSP_I2S_NUM,I2S_ROLE_MASTER);
    chan.auto_clear=true;
    chan.dma_desc_num=4;
    chan.dma_frame_num=240;
    i2s_std_config_t std_cfg={
        .clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000),
        .slot_cfg=I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO),
        .gpio_cfg={.mclk=BSP_I2S_MCLK,.bclk=BSP_I2S_SCLK,.ws=BSP_I2S_LCLK,
                   .dout=BSP_I2S_DOUT,.din=BSP_I2S_DSIN},
    };
    if(i2s_new_channel(&chan,&tx,&rx)!=ESP_OK||!tx||!rx)goto fail;
    if(i2s_channel_init_std_mode(tx,&std_cfg)!=ESP_OK||i2s_channel_init_std_mode(rx,&std_cfg)!=ESP_OK)goto fail;
    tx_on=i2s_channel_enable(tx)==ESP_OK;
    if(!tx_on)goto fail;
    rx_on=i2s_channel_enable(rx)==ESP_OK;
    if(!rx_on)goto fail;
    audio_codec_i2s_cfg_t data={.port=CONFIG_BSP_I2S_NUM,.rx_handle=rx,.tx_handle=tx};
    shared=audio_codec_new_i2s_data(&data);
    if(shared)return shared;
fail:
    if(tx_on)i2s_channel_disable(tx);
    if(rx_on)i2s_channel_disable(rx);
    if(tx)i2s_del_channel(tx);
    if(rx)i2s_del_channel(rx);
    ESP_LOGW("don_audio","No se inicializo I2S.");
    return NULL;
}

static esp_codec_dev_handle_t don_codec(bool speaker)
{
    const audio_codec_data_if_t *data=don_audio_bus();
    if(!data)return NULL;
    audio_codec_i2c_cfg_t cfg={.port=BSP_I2C_NUM,
        .addr=speaker?ES8311_CODEC_DEFAULT_ADDR:ES7210_CODEC_DEFAULT_ADDR,.bus_handle=bsp_i2c_get_handle()};
    const audio_codec_ctrl_if_t *ctrl=audio_codec_new_i2c_ctrl(&cfg);
    if(!ctrl)return NULL;
    const audio_codec_if_t *codec=NULL;
    const audio_codec_gpio_if_t *gpio=NULL;
    if(speaker){
        gpio=audio_codec_new_gpio();
        if(gpio){
            es8311_codec_cfg_t out={.ctrl_if=ctrl,.gpio_if=gpio,.codec_mode=ESP_CODEC_DEV_WORK_MODE_DAC,
                .pa_pin=BSP_POWER_AMP_IO,.use_mclk=true,.hw_gain={.pa_voltage=5.0,.codec_dac_voltage=3.3}};
            codec=es8311_codec_new(&out);
        }
    } else {
        es7210_codec_cfg_t in={.ctrl_if=ctrl};
        codec=es7210_codec_new(&in);
    }
    if(codec){
        esp_codec_dev_cfg_t dev={.dev_type=speaker?ESP_CODEC_DEV_TYPE_OUT:ESP_CODEC_DEV_TYPE_IN,
                                 .codec_if=codec,.data_if=data};
        esp_codec_dev_handle_t handle=esp_codec_dev_new(&dev);
        if(handle)return handle;
        audio_codec_delete_codec_if(codec);
    }
    if(gpio)audio_codec_delete_gpio_if(gpio);
    audio_codec_delete_ctrl_if(ctrl);
    return NULL;
}
