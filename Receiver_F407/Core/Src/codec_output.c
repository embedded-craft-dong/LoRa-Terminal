#include "platform.h"
#include "fatfs.h"
#include "i2c.h"
#include "i2s.h"

static Platform_AudioCallback volatile audio_callback;
static bool audio_running;
static bool codec_initialized;

uint32_t Platform_Millis(void) { return HAL_GetTick(); }

void Platform_MemoryBarrier(void) { __DMB(); }

/* WM8978: register[6:0] + value[8:0] packed into two I2C bytes. */
static bool Codec_Write(uint8_t reg, uint16_t value)
{
  uint8_t data[2];
  data[0] = (uint8_t)((reg << 1) | ((value >> 8) & 1U));
  data[1] = (uint8_t)value;
  return HAL_I2C_Master_Transmit(&hi2c1, 0x1AU << 1,
                                 data, 2U, 100U) == HAL_OK;
}

/* Preserve speaker gain; use a lower maximum for the headphone driver. */
static uint8_t volume_percent = 100;
static bool output_muted = true;
static Platform_AudioOutput audio_output = PLATFORM_AUDIO_SPEAKER;
static bool output_prepared, output_settling, output_fault;
static uint32_t output_time;

static bool OutputVolumes(bool force_mute)
{
  bool mute = force_mute || output_muted || output_settling || output_fault ||
              !output_prepared || volume_percent == 0U;
  uint16_t hp = (uint16_t)((volume_percent * 32U + 50U) / 100U);
  uint16_t sp = (uint16_t)((volume_percent * 40U + 50U) / 100U);
  bool ok;
  if (mute || audio_output != PLATFORM_AUDIO_HEADPHONES) { hp |= 0x040U; }
  if (mute || audio_output != PLATFORM_AUDIO_SPEAKER) { sp |= 0x040U; }
  ok = Codec_Write(52U, hp);
  ok &= Codec_Write(53U, hp | 0x100U);
  ok &= Codec_Write(54U, sp);
  ok &= Codec_Write(55U, sp | 0x100U);
  return ok;
}

static bool OutputFailed(void)
{
  output_fault = true;
  output_settling = false;
  (void)OutputVolumes(true);
  (void)Codec_Write(2U, 0U);
  (void)Codec_Write(3U, 0U);
  return false; /* WAV_Process performs DMA/file cleanup in main context. */
}

static bool ConfigureOutput(Platform_AudioOutput output)
{
  bool speaker = output == PLATFORM_AUDIO_SPEAKER;
  /* Break before make: mute both pairs before changing either mixer/power. */
  if (!OutputVolumes(true) || !Codec_Write(2U, 0U) ||
      !Codec_Write(3U, 0x00FU) ||
      !Codec_Write(43U, speaker ? 0x010U : 0U) ||
      !Codec_Write(49U, speaker ? 0x062U : 0x002U) ||
      /* -6 dB per DAC before summing L+R for the bridge speaker. */
      !Codec_Write(11U, speaker ? 0x0F3U : 0x0FFU) ||
      !Codec_Write(12U, speaker ? 0x1F3U : 0x1FFU) ||
      !Codec_Write(3U, speaker ? 0x06FU : 0x00FU) ||
      !Codec_Write(2U, speaker ? 0U : 0x180U)) { return OutputFailed(); }
  audio_output = output;
  output_settling = true;
  output_time = Platform_Millis();
  return true;
}

bool Platform_AudioSetOutput(Platform_AudioOutput output)
{
  if (output != PLATFORM_AUDIO_SPEAKER && output != PLATFORM_AUDIO_HEADPHONES)
    { return false; }
  if (output_fault) { return false; }
  if (output == audio_output) { return true; }
  /* Idle selection takes effect at the next start, without powering outputs. */
  if (!output_prepared) { audio_output = output; return true; }
  return ConfigureOutput(output);
}
Platform_AudioOutput Platform_AudioGetOutput(void) { return audio_output; }

bool Platform_AudioProcess(void)
{
  if (output_fault) { return false; }
  if (output_settling && Platform_Millis() - output_time >= 100U)
  {
    output_settling = false;
    if (!OutputVolumes(false)) { return OutputFailed(); }
  }
  return true;
}

bool Platform_AudioSetVolume(uint8_t percent)
{
  volume_percent = percent > 100U ? 100U : percent;
  if (!codec_initialized) { return true; }
  if (output_fault) { return false; }
  return OutputVolumes(false) || OutputFailed();
}
uint8_t Platform_AudioVolume(void) { return volume_percent; }

bool Platform_AudioInit(void)
{
  static const struct {
    uint8_t reg;
    uint16_t value;
    uint16_t delay_ms;
  } steps[] = {
    {52U, 0x040U,   0U}, /* Left headphone mute, minimum volume. */
    {53U, 0x140U,   0U}, /* Right mute; HPVU commits both volumes. */
    {54U, 0x040U,   0U}, /* Mute speaker outputs during configuration. */
    {55U, 0x140U,   0U},
    {56U, 0x041U,   0U}, /* OUT3 mute; preserve default route bit. */
    {57U, 0x041U,   0U}, /* OUT4 mute; preserve default route bit. */
    {10U, 0x048U,   0U}, /* DAC soft mute, 128x oversampling. */
    { 3U, 0x00FU,   0U}, /* Enable L/R DACs and L/R output mixers. */
    { 1U, 0x007U, 500U}, /* BUFIOEN + fast VMID charge (5 kohm). */
    { 1U, 0x00DU,   0U}, /* BIASEN + BUFIOEN + VMID 75 kohm. */
    { 2U, 0x000U,   0U}, /* Headphone and input stages stay disabled. */
    { 4U, 0x010U,   0U}, /* Philips I2S, 16-bit, stereo. */
    { 6U, 0x000U,   0U}, /* External MCLK /1; slave BCLK/LRC. */
    { 7U, 0x000U,   0U}, /* Digital filter coefficients for 48 kHz. */
    {50U, 0x001U,   0U}, /* Left DAC to left mixer; no bypass. */
    {51U, 0x001U,   0U}  /* Right DAC to right mixer; no bypass. */
  };
  uint32_t i;
  /* Bias/configuration stays valid between tracks. The WAV layer gives the
   * output drivers 100 ms to settle without blocking the UI. */
  output_muted = true;
  output_fault = false;
  output_prepared = true;
  if (codec_initialized) { return ConfigureOutput(audio_output); }
  HAL_Delay(100U);
  if (!Codec_Write(0U, 0U)) { return false; }
  HAL_Delay(10U);
  for (i = 0U; i < sizeof(steps) / sizeof(steps[0]); i++)
  {
    if (!Codec_Write(steps[i].reg, steps[i].value)) { return false; }
    if (steps[i].delay_ms) { HAL_Delay(steps[i].delay_ms); }
  }
  codec_initialized = true;
  return ConfigureOutput(audio_output);
}

bool Platform_AudioPause(bool paused)
{
  if (paused)
  {
    bool ok; output_muted = true;
    ok = OutputVolumes(false);
    ok &= HAL_I2S_DMAPause(&hi2s2) == HAL_OK;
    return ok;
  }
  if (HAL_I2S_DMAResume(&hi2s2) != HAL_OK) { return false; }
  output_muted = false;
  return OutputVolumes(false);
}

bool Platform_AudioStart(int16_t *samples, uint16_t count,
                         Platform_AudioCallback callback)
{
  audio_callback = callback;
  audio_running = true;
  if (HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)samples, count) != HAL_OK)
  {
    audio_running = false;
    return false;
  }
  /* Start valid data/clocks before releasing mute. */
  output_muted = false;
  return Codec_Write(10U, 0x008U) && OutputVolumes(false);
}

void Platform_AudioAbort(void)
{
  CLEAR_BIT(hi2s2.Instance->CR2, SPI_CR2_TXDMAEN);
}

bool Platform_AudioStop(void)
{
  bool ok = true;
  audio_callback = 0;
  /* Try every shutdown step even when one I2C write fails. */
  output_muted = true;
  output_prepared = false;
  output_settling = false;
  ok &= OutputVolumes(true);
  ok &= Codec_Write(10U, 0x048U);
  ok &= Codec_Write(2U, 0x000U);
  ok &= Codec_Write(3U, 0x000U);
  if (audio_running)
  {
    ok &= HAL_I2S_DMAStop(&hi2s2) == HAL_OK;
    audio_running = false;
  }
  output_fault = false;
  return ok;
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI2 && audio_callback) { audio_callback(0); }
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI2 && audio_callback) { audio_callback(1); }
}

void HAL_I2S_ErrorCallback(I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI2 && audio_callback) { audio_callback(-1); }
}
