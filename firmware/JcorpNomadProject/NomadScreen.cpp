// 2026-11-27: Replaced the Waveshare SPI driver with the LilyGO parallel ST7789 driver.
#include "NomadScreen.h"
#include <esp_attr.h>
#include <esp_lcd_io_i80.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include <driver/gpio.h>

volatile uint32_t g_lcdFlushes = 0;

namespace {

constexpr int kReadPin = 9;
constexpr gpio_num_t kBacklight = GPIO_NUM_38;
constexpr int kBacklightSteps = 16;
constexpr int kColumnOffset = 35;
constexpr uint32_t kTickMs = 5;

esp_lcd_i80_bus_handle_t s_bus;
esp_lcd_panel_io_handle_t s_io;
esp_lcd_panel_handle_t s_panel;
lv_disp_drv_t s_disp;
lv_disp_draw_buf_t s_drawBuffer;
// An even number of complete scan lines, in internal SRAM for the LCD DMA.
alignas(4) DMA_ATTR static lv_color_t s_pixels[SCREEN_W * 16];

StaticSemaphore_t s_backlightMutexBuffer;
SemaphoreHandle_t s_backlightMutex;
portMUX_TYPE s_pulseLock = portMUX_INITIALIZER_UNLOCKED;
int s_backlightLevel;

// LCD DMA owns the LVGL buffer until this callback runs.
bool finished(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t *, void *ctx) {
  g_lcdFlushes = g_lcdFlushes + 1;
  lv_disp_flush_ready(static_cast<lv_disp_drv_t *>(ctx));
  return false;
}

esp_err_t panelBegin() {
  pinMode(kReadPin, OUTPUT);
  digitalWrite(kReadPin, HIGH);
  pinMode(kBacklight, OUTPUT);
  digitalWrite(kBacklight, LOW);

  esp_lcd_i80_bus_config_t bus{};
  bus.dc_gpio_num = 7;
  bus.wr_gpio_num = 8;
  bus.clk_src = LCD_CLK_SRC_PLL160M;
  const int dataPins[] = {39, 40, 41, 42, 45, 46, 47, 48};
  for (size_t i = 0; i < 8; ++i) bus.data_gpio_nums[i] = dataPins[i];
  bus.bus_width = 8;
  bus.max_transfer_bytes = sizeof(s_pixels);
  bus.dma_burst_size = 4;
  esp_err_t result = esp_lcd_new_i80_bus(&bus, &s_bus);
  if (result != ESP_OK) return result;

  esp_lcd_panel_io_i80_config_t io{};
  io.cs_gpio_num = 6;
  io.pclk_hz = 16 * 1000 * 1000;
  io.trans_queue_depth = 1;
  io.on_color_trans_done = finished;
  io.user_ctx = &s_disp;
  io.lcd_cmd_bits = 8;
  io.lcd_param_bits = 8;
  io.dc_levels.dc_data_level = 1;
  result = esp_lcd_new_panel_io_i80(s_bus, &io, &s_io);
  if (result != ESP_OK) return result;

  esp_lcd_panel_dev_config_t panel{};
  panel.reset_gpio_num = 5;
  panel.rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB;
  panel.data_endian = LCD_RGB_DATA_ENDIAN_LITTLE;
  panel.bits_per_pixel = 16;
  result = esp_lcd_new_panel_st7789(s_io, &panel, &s_panel);
  if (result != ESP_OK) return result;
  result = esp_lcd_panel_reset(s_panel);
  if (result != ESP_OK) return result;
  result = esp_lcd_panel_init(s_panel);
  if (result != ESP_OK) return result;
  // Register values for the current 1.9-inch panel, from LilyGO's MIT-licensed factory example.
  // The IDF driver has already set sleep-out, pixel format and RGB565 byte order.
  struct PanelSetting { uint8_t command, size, bytes[14]; };
  static constexpr PanelSetting tuning[] = {
    {0xB2, 5, {0x0B, 0x0B, 0x00, 0x33, 0x33}},
    {0xB7, 1, {0x75}},
    {0xBB, 1, {0x28}},
    {0xC0, 1, {0x2C}},
    {0xC2, 1, {0x01}},
    {0xC3, 1, {0x1F}},
    {0xC6, 1, {0x13}},
    {0xD0, 1, {0xA7}},
    {0xD0, 2, {0xA4, 0xA1}},
    {0xD6, 1, {0xA1}},
    {0xE0, 14, {0xF0, 0x05, 0x0A, 0x06, 0x06, 0x03, 0x2B, 0x32, 0x43, 0x36, 0x11, 0x10, 0x2B, 0x32}},
    {0xE1, 14, {0xF0, 0x08, 0x0C, 0x0B, 0x09, 0x24, 0x2B, 0x22, 0x43, 0x38, 0x15, 0x16, 0x2F, 0x37}},
  };
  for (const PanelSetting &setting : tuning) {
    result = esp_lcd_panel_io_tx_param(s_io, setting.command, setting.bytes, setting.size);
    if (result != ESP_OK) return result;
  }
  result = esp_lcd_panel_invert_color(s_panel, true);
  if (result != ESP_OK) return result;
  result = esp_lcd_panel_set_gap(s_panel, kColumnOffset, 0);
  if (result != ESP_OK) return result;
  return esp_lcd_panel_disp_on_off(s_panel, true);
}

void roundArea(lv_disp_drv_t *, lv_area_t *area) {
  // RGB565 uses two bytes per pixel. Even-width transfers meet 4-byte DMA alignment.
  area->x1 &= ~1;
  area->x2 |= 1;
}

void flush(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *pixels) {
  if (s_panel && esp_lcd_panel_draw_bitmap(s_panel, area->x1, area->y1,
                                          area->x2 + 1, area->y2 + 1, pixels) == ESP_OK) {
    return;
  }
  lv_disp_flush_ready(drv);
}

void tick(void *) { lv_tick_inc(kTickMs); }

}  // namespace

void screenBegin() {
  s_backlightMutex = xSemaphoreCreateMutexStatic(&s_backlightMutexBuffer);
  const esp_err_t result = panelBegin();
  if (result == ESP_OK) {
    screenBacklight(100);
  } else {
    Serial.printf("[LCD] Panel init failed: %s\n", esp_err_to_name(result));
    if (s_panel) esp_lcd_panel_del(s_panel);
    if (s_io) esp_lcd_panel_io_del(s_io);
    if (s_bus) esp_lcd_del_i80_bus(s_bus);
    s_panel = nullptr;
  }

  lv_init();
  lv_disp_draw_buf_init(&s_drawBuffer, s_pixels, nullptr, sizeof(s_pixels) / sizeof(s_pixels[0]));
  lv_disp_drv_init(&s_disp);
  s_disp.hor_res = SCREEN_W;
  s_disp.ver_res = SCREEN_H;
  s_disp.rounder_cb = roundArea;
  s_disp.flush_cb = flush;
  s_disp.draw_buf = &s_drawBuffer;
  lv_disp_drv_register(&s_disp);

  esp_timer_create_args_t args{};
  args.callback = tick;
  args.name = "lvgl_tick";
  esp_timer_handle_t timer = nullptr;
  if (esp_timer_create(&args, &timer) == ESP_OK) esp_timer_start_periodic(timer, kTickMs * 1000);
}

void screenFlip(bool upsideDown) {
  if (s_panel) esp_lcd_panel_mirror(s_panel, upsideDown, upsideDown);
}

void screenBacklight(uint8_t percent) {
  if (percent > 100 || !s_backlightMutex || !s_panel) return;
  const int target = (percent * kBacklightSteps + 99) / 100;
  xSemaphoreTake(s_backlightMutex, portMAX_DELAY);
  if (target == 0) {
    // A long low pulse resets the LilyGO backlight controller.
    gpio_set_level(kBacklight, 0);
    delay(3);
  } else if (target != s_backlightLevel) {
    if (s_backlightLevel == 0) {
      gpio_set_level(kBacklight, 1);
      esp_rom_delay_us(30);
      s_backlightLevel = kBacklightSteps;
    }
    const int pulses = (s_backlightLevel - target + kBacklightSteps) % kBacklightSteps;
    portENTER_CRITICAL(&s_pulseLock);
    for (int pulse = 0; pulse < pulses; ++pulse) {
      gpio_set_level(kBacklight, 0);
      esp_rom_delay_us(1);
      gpio_set_level(kBacklight, 1);
      esp_rom_delay_us(1);
    }
    portEXIT_CRITICAL(&s_pulseLock);
  }
  s_backlightLevel = target;
  xSemaphoreGive(s_backlightMutex);
}
