# ESP32 ChatGLM

[简体中文](README-zh.md)

ESP32 ChatGLM is firmware for a local browser-based chat interface on ESP32-S3. The device sends requests to the Zhipu BigModel standard API over HTTPS. Model inference runs in the cloud. The browser connects to the device on the local network.

The default model is **GLM-5.3** (`glm-5.3`). As of December 1, 2026, it is the latest flagship listed for the standard Chat Completions API. Zhipu lists GLM-5.4 for GLM Coding Plan and states that public model API access is pending. Use a standard API key with access to the selected model and consult the current pricing and quota for your account. [GLM-5.3][glm53] · [Chat Completions][chat-api] · [GLM-5.4 availability][glm54] · [Coding Plan FAQ][coding-faq] · [API pricing][pricing]

## Capabilities

| Feature | Firmware behavior |
| --- | --- |
| Web chat | Password-protected, responsive interface with light and dark themes, a UTF-8 byte counter and keyboard submission. The device serves all page assets. |
| Request modes | Streaming by default with incremental reply updates. Synchronous completion and asynchronous job polling are also configurable. |
| Conversation context | One shared conversation per device, with up to four recent completed turns within an 8 KiB serialized history budget. Flash persistence is optional. |
| Voice input | Optional analog microphone recording and transcription through `glm-asr-2512`. The resulting text enters the same chat flow. |
| Voice output | Optional GB2312 UART playback through an SNR9816VR_TTS-compatible module for replies to microphone input. |

## Build and upload

The reference build uses the **ESP32-S3 Dev Module** configuration with 16 MB flash and OPI PSRAM, matching the intended YD-ESP32-S3-N16R8 configuration. Set the flash size, PSRAM type and partition scheme for the actual board. The reference software versions are Arduino-ESP32 **3.3.13**, ArduinoJson **7.4.3** and, for UART speech output builds, UTF8ToGB2312 **1.3.10**.

1. Install Arduino IDE 2 or Arduino CLI. In Arduino IDE, add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` under **Additional Boards Manager URLs**. Install `esp32` by Espressif Systems in Boards Manager and `ArduinoJson` in Library Manager. [Arduino-ESP32 installation guide][esp32-install]
2. Copy [`ChatGLM/secrets.example.h`](ChatGLM/secrets.example.h) to `ChatGLM/secrets.h`. Set `CHAT_WIFI_SSID`, `CHAT_WIFI_PASSWORD`, `CHAT_BIGMODEL_API_KEY` and `CHAT_WEB_PASSWORD`. The web password must contain 12–64 visible ASCII characters without spaces. For PEAP, configure `CHAT_WIFI_IDENTITY` and the network administrator's PEM CA in `CHAT_WIFI_PEAP_CA`. Set `CHAT_WIFI_PEAP_DOMAIN` to the expected RADIUS certificate name when available. The template includes two optional fallback profiles. [BigModel API keys][keys]
3. Open [`ChatGLM/ChatGLM.ino`](ChatGLM/ChatGLM.ino), select the board and serial port, then upload. Open the serial monitor at **115200 baud**. On ESP32-S3 boards using native USB for serial monitoring, enable **USB CDC On Boot**.
4. Open the address printed by the device, in the form `http://<device-ip>:9898/`, from the same network. Sign in as `chat` using `CHAT_WEB_PASSWORD`.

Run these Arduino CLI commands from the repository root to compile the reference configuration.

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.13 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install ArduinoJson@7.4.3
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc ChatGLM
```

Edit [`chatconfig.h`](ChatGLM/chatconfig.h) to change the firmware settings below.

| Setting | Default | Description |
| --- | --- | --- |
| `Model` | `glm-5.3` | Standard API model ID. When selecting a different model, verify availability for the configured request mode. |
| `CHAT_MODE` | `Streaming` | `Streaming`, `Sync` or `Async`. The web interface shows the configured model and request mode. |
| `SystemPrompt` | Concise multilingual assistant | Optional system message. Set it to an empty string to omit it. |
| `MaxTokens` | `2048` | Cloud output budget. GLM-5.3 uses `reasoning_effort: low` with thinking enabled as required by the model. |
| `CHAT_PERSIST_HISTORY` | `0` | Set to `1` to save recent turns in the device's NVS partition. |
| `CHAT_ENABLE_MIC` / `CHAT_ENABLE_UART_TTS` | `0` / `0` | Set to `1` to enable each optional hardware feature. Install `UTF8ToGB2312` for UART speech output. |

## Conversation and local API

The device accepts one operation at a time. The input limit is 2,048 UTF-8 bytes and the assembled reply limit is 8,192 bytes. Send with the button or Ctrl/⌘+Enter. The page loads the device's recent turns, displays up to 20 turns while open, and resynchronizes from the device if it misses an operation. If submission times out, the page preserves the draft so you can check whether the device accepted it before retrying.

The browser and the hardware buttons use the same conversation. An authenticated client can also call the following local routes. Mutating requests require the `X-ESP32-Chat: 1` header.

| Method and path | Result |
| --- | --- |
| `POST /api/chat` | Accepts a UTF-8 plain-text body. Returns `202` when queued, `409` when busy, `408` on upload timeout, or `413` when the body exceeds the limit. |
| `GET /api/status` | Returns the current phase, model, mode, prompt, reply and any error details. A request without `after` also returns the retained `turns`. `retained: true` means the latest completed turn is in that history. Pass `?after=<revision>` for a status update or `204` when unchanged. |
| `DELETE /api/history` | Queues a reset of the shared conversation. Returns `202` when queued or `409` when busy. Check status for the final result. |

Without NVS persistence, a reboot clears the context. With persistence enabled, a failed flash write leaves the turn available in memory and displays a warning. Clearing requires a successful flash update and otherwise leaves the conversation available. When no NVS snapshot exists, the firmware can import adjacent user/assistant pairs from the previous SPIFFS `/chat_history.json` file up to 16 KiB. The source file remains on the device. The routes above replace `/send` and `/receiveTextMessage` from earlier firmware.

## Optional audio hardware

| Connection | ESP32-S3 default |
| --- | --- |
| Analog microphone output, such as MAX9814 OUT | GPIO 4 (ADC1) |
| Record button, momentary contact to GND | GPIO 6 |
| Clear button, momentary contact to GND | GPIO 7 |
| SNR9816VR_TTS RX | GPIO 17, ESP32 UART1 TX |

UART1 runs at **115200 baud, 8N1**. If upgrading from the earlier GPIO 0 and GPIO 1 wiring, move the module RX lead to GPIO 17. GPIO 18 is assigned as UART1 RX. The firmware sends speech commands over TX.

Use a common ground and verify the module's power and signal levels before connecting it. Enable PSRAM for microphone builds. Press the record button once and speak for approximately three seconds. The device sends a mono 16 kHz, signed 16-bit PCM WAV to BigModel for transcription, then submits the transcription to the configured chat model. When the UART option is enabled, the firmware sends up to the first 480 UTF-8 bytes of the reply, cut at a character boundary and converted to GB2312. Playback depends on the module's supported encoding, languages and UART protocol. [BigModel speech recognition][asr] · [ESP32-S3 ADC driver][adc] · [UTF8ToGB2312][gb2312]

## Deployment and support

- Use the built-in HTTP interface on a trusted local network. HTTP Basic credentials and messages travel without encryption between browser and device. The device-to-BigModel connection uses certificate-validated HTTPS and requires network time and outbound Internet access.
- PEAP checks the configured CA and RADIUS certificate name, when supplied. A cold start without valid time defers PEAP certificate date checks until the device obtains network time and reconnects.
- Use deployment-specific credentials. `secrets.h` is excluded from Git. Credentials set at build time are embedded in the firmware image. For commercial deployments with a shared service key, keep that key in a managed backend instead of distributing it in device images.
- Voice input sends the recording to BigModel. Chats send the prompt and retained context. If flash persistence is enabled, conversation text also resides on the device. Account for these data flows in provisioning, privacy disclosures and device decommissioning.
- The reference ESP32-S3 build was checked in streaming and synchronous modes, and in asynchronous mode with microphone capture, UART speech and NVS persistence enabled. Local tests used simulated responses to check parsing, history, HTTP handlers and browser interactions.
- Validate the intended board, network and account before shipping. Check initial time sync, Wi-Fi recovery, all enabled request modes against BigModel, Chinese and English multi-turn chat, conversation reset, and any enabled audio hardware. Live cloud, PEAP and hardware tests require a device and the relevant network and credentials.

If the interface is unavailable, check the IP printed in the serial monitor, the local network and the configured web password. For HTTPS failures, verify network time, DNS and outbound TCP 443. For HTTP `401` or `403` from BigModel, check the API key and model access. For `429`, check the account's available quota and limits. When reporting an issue, include the board variant, Arduino-ESP32 version, model, request mode, HTTP status and relevant redacted serial output. [Issue tracker][issues]

## License

The project source is distributed under the [Apache License 2.0](LICENSE). When distributing compiled firmware, review the license and notice obligations for the components included in your build. BigModel API use is subject to the provider's terms and applicable pricing. [Arduino-ESP32][esp32-core] · [ArduinoJson][arduinojson] · [UTF8ToGB2312][gb2312] · [BigModel API documentation][intro]

[adc]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/adc/adc_continuous.html
[arduinojson]: https://github.com/bblanchon/ArduinoJson
[asr]: https://docs.bigmodel.cn/cn/guide/models/sound-and-video/glm-asr-2512
[chat-api]: https://docs.bigmodel.cn/api-reference
[coding-faq]: https://docs.bigmodel.cn/cn/coding-plan/faq
[esp32-core]: https://github.com/espressif/arduino-esp32
[esp32-install]: https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html
[gb2312]: https://github.com/TikaFlow/UTF8ToGB2312
[glm53]: https://docs.bigmodel.cn/cn/guide/models/text/glm-5.3
[glm54]: https://docs.bigmodel.cn/cn/guide/models/glm-5.4
[intro]: https://docs.bigmodel.cn/cn/api/introduction
[issues]: https://github.com/blueokanna/ESP32-ChatGLM/issues
[keys]: https://bigmodel.cn/usercenter/proj-mgmt/apikeys
[pricing]: https://docs.bigmodel.cn/cn/guide/start/pricing
