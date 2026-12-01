#include "voice.h"

#include "chatconfig.h"

#if CHAT_ENABLE_MIC
#include <esp_adc/adc_continuous.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <memory>
#include <soc/soc_caps.h>

#if !CONFIG_IDF_TARGET_ESP32S3
#error "The analog microphone configuration targets ESP32-S3."
#endif

namespace {
constexpr uint32_t SampleRate = 16000;
constexpr size_t SampleCount = SampleRate * 3;
constexpr size_t PcmBytes = SampleCount * 2;
constexpr size_t WavHeaderBytes = 44;
constexpr size_t AdcFrameBytes = 512;
constexpr char FormType[] = "multipart/form-data; boundary=ESP32ChatGLMAudioForm";
constexpr char FormStart[] =
    "--ESP32ChatGLMAudioForm\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\nglm-asr-2512\r\n"
    "--ESP32ChatGLMAudioForm\r\nContent-Disposition: form-data; name=\"file\"; filename=\"recording.wav\"\r\n"
    "Content-Type: audio/wav\r\n\r\n";
constexpr char FormEnd[] = "\r\n--ESP32ChatGLMAudioForm--\r\n";

void write16(uint8_t *out, uint16_t value) {
  out[0] = value & 0xff;
  out[1] = value >> 8;
}

void write32(uint8_t *out, uint32_t value) {
  write16(out, value & 0xffff);
  write16(out + 2, value >> 16);
}

void writeWavHeader(uint8_t *wav) {
  memcpy(wav, "RIFF", 4);
  write32(wav + 4, PcmBytes + 36);
  memcpy(wav + 8, "WAVEfmt ", 8);
  write32(wav + 16, 16);
  write16(wav + 20, 1);
  write16(wav + 22, 1);
  write32(wav + 24, SampleRate);
  write32(wav + 28, SampleRate * 2);
  write16(wav + 32, 2);
  write16(wav + 34, 16);
  memcpy(wav + 36, "data", 4);
  write32(wav + 40, PcmBytes);
}

portMUX_TYPE adcLock = portMUX_INITIALIZER_UNLOCKED;
bool adcOverflow = false;

bool IRAM_ATTR markAdcOverflow(adc_continuous_handle_t, const adc_continuous_evt_data_t *, void *) {
  portENTER_CRITICAL_ISR(&adcLock);
  adcOverflow = true;
  portEXIT_CRITICAL_ISR(&adcLock);
  return false;
}

bool takeAdcOverflow() {
  portENTER_CRITICAL(&adcLock);
  const bool overflow = adcOverflow;
  adcOverflow = false;
  portEXIT_CRITICAL(&adcLock);
  return overflow;
}

bool recordPcm(uint8_t *pcm) {
  adc_unit_t unit;
  adc_channel_t channel;
  if (adc_continuous_io_to_channel(Config::MicPin, &unit, &channel) != ESP_OK || unit != ADC_UNIT_1) return false;
  adc_continuous_handle_cfg_t handleConfig = {};
  handleConfig.max_store_buf_size = 4096;
  handleConfig.conv_frame_size = AdcFrameBytes;
  adc_continuous_handle_t adc = nullptr;
  if (adc_continuous_new_handle(&handleConfig, &adc) != ESP_OK) return false;

  adc_digi_pattern_config_t pattern = {};
  pattern.atten = ADC_ATTEN_DB_12;
  pattern.bit_width = ADC_BITWIDTH_12;
  pattern.channel = channel;
  pattern.unit = unit;
  adc_continuous_config_t input = {};
  input.sample_freq_hz = SampleRate;
  input.conv_mode = ADC_CONV_SINGLE_UNIT_1;
  input.format = ADC_DIGI_OUTPUT_FORMAT_TYPE2;
  input.pattern_num = 1;
  input.adc_pattern = &pattern;
  takeAdcOverflow();
  adc_continuous_evt_cbs_t callbacks = {};
  callbacks.on_pool_ovf = markAdcOverflow;
  if (adc_continuous_config(adc, &input) != ESP_OK ||
      adc_continuous_register_event_callbacks(adc, &callbacks, nullptr) != ESP_OK ||
      adc_continuous_start(adc) != ESP_OK) {
    adc_continuous_deinit(adc);
    return false;
  }

  static_assert(sizeof(adc_digi_output_data_t) == SOC_ADC_DIGI_RESULT_BYTES);
  uint8_t frame[AdcFrameBytes];
  uint32_t total = 0;
  size_t samples = 0;
  const unsigned started = millis();
  bool overflow = false;
  while (samples < SampleCount && !overflow && millis() - started < 4000) {
    uint32_t bytes = 0;
    if (adc_continuous_read(adc, frame, sizeof(frame), &bytes, 250) != ESP_OK) break;
    overflow = takeAdcOverflow();
    for (size_t offset = 0; offset + SOC_ADC_DIGI_RESULT_BYTES <= bytes && samples < SampleCount; offset += SOC_ADC_DIGI_RESULT_BYTES) {
      adc_digi_output_data_t value;
      memcpy(&value, frame + offset, sizeof(value));
      if (value.type2.channel == channel && value.type2.unit == unit) {
        write16(pcm + samples * 2, value.type2.data);
        total += value.type2.data;
        ++samples;
      }
    }
  }
  const auto stop = adc_continuous_stop(adc);
  const auto deinit = adc_continuous_deinit(adc);
  if (stop != ESP_OK || deinit != ESP_OK || samples != SampleCount || overflow || takeAdcOverflow()) return false;

  const int mean = total / SampleCount;
  for (size_t i = 0; i < PcmBytes; i += 2) {
    const int raw = pcm[i] | (pcm[i + 1] << 8);
    const int sample = constrain((raw - mean) * 16, -32768, 32767);
    write16(pcm + i, static_cast<uint16_t>(sample));
  }
  return true;
}
}  // namespace
#endif

CloudResult recordAndTranscribe(String &prompt) {
#if CHAT_ENABLE_MIC
  constexpr size_t headSize = sizeof(FormStart) - 1;
  constexpr size_t tailSize = sizeof(FormEnd) - 1;
  constexpr size_t bodySize = headSize + WavHeaderBytes + PcmBytes + tailSize;
  auto *buffer = static_cast<uint8_t *>(heap_caps_malloc(bodySize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!buffer) buffer = static_cast<uint8_t *>(malloc(bodySize));
  std::unique_ptr<uint8_t, decltype(&free)> body(buffer, free);
  if (!body) return {"Could not allocate the microphone recording buffer."};
  uint8_t *wav = buffer + headSize;
  if (!recordPcm(wav + WavHeaderBytes)) return {"Microphone capture failed. Check the ADC pin, wiring and sample rate."};
  memcpy(buffer, FormStart, headSize);
  writeWavHeader(wav);
  memcpy(wav + WavHeaderBytes + PcmBytes, FormEnd, tailSize);
  return requestTranscription(buffer, bodySize, FormType, prompt);
#else
  return {"Microphone capture is disabled in this build."};
#endif
}

#if CHAT_ENABLE_UART_TTS
#include <UTF8ToGB2312.h>
#include "utf8.h"
#endif

void beginSpeech() {
#if CHAT_ENABLE_UART_TTS
  Serial1.begin(115200, SERIAL_8N1, Config::SpeechRx, Config::SpeechTx);
#endif
}

void speakReply(const String &reply) {
#if CHAT_ENABLE_UART_TTS
  constexpr unsigned SpeechBytes = 480;
  unsigned end = min(reply.length(), SpeechBytes);
  while (end && (static_cast<uint8_t>(reply[end]) & 0xc0) == 0x80) --end;
  if (!end || !validUtf8(reply.c_str(), end)) return;
  const String excerpt(reply.c_str(), end);
  if (excerpt.length() != end) return;
  const String text = U2GB::get(excerpt);
  if (text.isEmpty() || text.length() > SpeechBytes) return;
  const size_t payload = text.length() + 3;
  const uint8_t header[] = {0xfd, static_cast<uint8_t>(payload >> 8), static_cast<uint8_t>(payload), 0x01, 0x01};
  uint8_t checksum = 0;
  for (uint8_t value : header) checksum ^= value;
  for (size_t i = 0; i < text.length(); ++i) checksum ^= static_cast<uint8_t>(text[i]);
  Serial1.write(header, sizeof(header));
  Serial1.write(reinterpret_cast<const uint8_t *>(text.c_str()), text.length());
  Serial1.write(checksum);
#endif
}
