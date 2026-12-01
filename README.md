# ESP32 ChatGLM

[简体中文](README-zh.md)

ESP32 ChatGLM turns an ESP32-S3 into a local chat device for phones and computers. Open the device's web page to chat with GLM over Wi-Fi. The firmware serves the interface and manages the conversation, while the Zhipu BigModel API runs inference. A MAX9814 microphone and SNR9816VR_TTS module can add voice input and playback.

| Hardware | Web interface |
| :---: | :---: |
| ![Original ESP32-S3 prototype with optional audio modules on a breadboard](docs/images/esp32-chatglm-prototype.jpg) | ![ESP32 ChatGLM web page with a conversation in dark mode](docs/images/web-chat.png) |
| Original project prototype. See the current GPIO assignments below. | Current interface captured in a local browser with a simulated reply. |

The firmware defaults to **GLM-5.3** (`glm-5.3`) and streams replies. As of December 1, 2026, Zhipu lists GLM-5.4 for GLM Coding Plan with standard model API access pending. Use a standard API key with access to your selected model. [GLM-5.3][glm53] · [GLM-5.4 availability][glm54] · [API pricing][pricing]

## Capabilities

| Feature | Firmware behavior |
| --- | --- |
| Web chat | Password-protected, responsive interface with light and dark themes, a UTF-8 byte counter and keyboard submission. The device serves all page assets. |
| Request modes | Streaming by default with incremental reply updates. Synchronous completion and asynchronous job polling are also configurable. |
| Conversation context | One shared conversation per device, with up to four recent completed turns within an 8 KiB serialized history budget. Flash persistence is optional. |
| Voice input | Optional analog microphone recording and transcription through `glm-asr-2512`. The resulting text enters the same chat flow. |
| Voice output | Optional GB2312 UART playback through an SNR9816VR_TTS-compatible module for replies to microphone input. |

## Quick start

You need an ESP32-S3 board, a USB data cable, a Wi-Fi network with Internet access and a BigModel standard API key. The reference board is the **YD-ESP32-S3-N16R8** with 16 MB flash and OPI PSRAM. The web chat works with the board alone. Audio hardware is optional. [BigModel API keys][keys]

1. In Arduino IDE 2, add `https://espressif.github.io/arduino-esp32/package_esp32_index.json` under **Additional Boards Manager URLs**. Install **esp32 by Espressif Systems 3.3.13** in Boards Manager and **ArduinoJson 7.4.3** in Library Manager. Install **UTF8ToGB2312 1.3.10** if you enable UART speech. [Arduino-ESP32 installation guide][esp32-install]
2. Copy [`ChatGLM/secrets.example.h`](ChatGLM/secrets.example.h) to `ChatGLM/secrets.h`. Fill in `CHAT_WIFI_SSID`, `CHAT_WIFI_PASSWORD`, `CHAT_BIGMODEL_API_KEY` and `CHAT_WEB_PASSWORD`. Paste the API key as issued. The firmware adds the `Bearer` prefix. Use 12–64 visible ASCII characters without spaces for the web password.
3. Open [`ChatGLM/ChatGLM.ino`](ChatGLM/ChatGLM.ino). Select the board settings below and the connected serial port, then upload. Open Serial Monitor at **115200 baud**. Enable **USB CDC On Boot** when using the board's native USB port for serial output.
4. Once the monitor prints `Chat interface: http://<device-ip>:9898/`, open that address from the same network. Sign in as `chat` with `CHAT_WEB_PASSWORD` and send a short message. The first cloud request may need to wait for the device clock to synchronize.

![ESP32S3 Dev Module selected in Arduino IDE](docs/images/esp32-board-selection.png)

| Arduino IDE setting | Reference value |
| --- | --- |
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| USB CDC On Boot | Enabled for native USB |
| Partition Scheme | 8M with spiffs (3MB APP/1.5MB SPIFFS) |

Use the flash size and PSRAM type fitted to your board. The reference partition scheme matches the original project's Arduino IDE setup. To preserve NVS and migrate an existing SPIFFS history, disable **Erase All Flash Before Sketch Upload** and keep the existing partition layout. The `8M with spiffs` and `Default 4MB with spiffs` schemes place SPIFFS at different offsets.

<details>
<summary>Build with Arduino CLI</summary>

Create `ChatGLM/secrets.h` in step 2, then run these commands from the repository root.

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.13 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install ArduinoJson@7.4.3
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=default_8MB ChatGLM
```

</details>

## Configuration

Set the `CHAT_` build switches in `ChatGLM/secrets.h`. Edit [`ChatGLM/chatconfig.h`](ChatGLM/chatconfig.h) for settings such as `Model`, `MaxTokens` and GPIO assignments.

| Setting | Default | Description |
| --- | --- | --- |
| `Model` | `glm-5.3` | Standard API model ID. When selecting a different model, verify availability for the configured request mode. |
| `CHAT_MODE` | `Streaming` | `Streaming`, `Sync` or `Async`. The web interface shows the configured model and request mode. |
| `SystemPrompt` | Concise multilingual assistant | Optional system message. Set it to an empty string to omit it. |
| `MaxTokens` | `2048` | Cloud output budget. GLM-5.3 uses `reasoning_effort: low` with thinking enabled as required by the model. |
| `CHAT_PERSIST_HISTORY` | `0` | Set to `1` to save recent turns in the device's NVS partition. |
| `CHAT_ENABLE_MIC` / `CHAT_ENABLE_UART_TTS` | `0` / `0` | Set to `1` to enable each optional hardware feature. Install `UTF8ToGB2312` for UART speech output. |

For PEAP, set `CHAT_WIFI_IDENTITY` and add the network administrator's PEM CA to `CHAT_WIFI_PEAP_CA`. Set `CHAT_WIFI_PEAP_DOMAIN` to the expected RADIUS certificate name when available. The secrets template includes two optional fallback Wi-Fi profiles.

Streaming and synchronous requests use `POST /chat/completions`. Asynchronous mode submits to `POST /async/chat/completions` and polls `GET /async-result/{id}`. Microphone transcription uses `POST /audio/transcriptions`. These paths are relative to `https://open.bigmodel.cn/api/paas/v4`. [BigModel API reference][api]

### Upgrading from the CustomJWT version

The current firmware authenticates with `Authorization: Bearer <API key>`. The Arduino build has no CustomJWT dependency. Coding Plan uses separate keys and an endpoint of its own. [BigModel authentication][intro] · [API key management][key-types]

The original project patch is preserved in [`CustomJWT.h`](CustomJWT.h) for reference when maintaining the older sketch. Arduino Library Manager's CustomJWT 2.1.2 still formats the `alg` field with the original space and omits Zhipu's `sign_type: SIGN` field. The space changes the encoded header bytes. The restored header retains the original implementation, including its unchecked buffer writes, so use it as historical reference. [CustomJWT upstream][jwt] · [Original setup guide][legacy]

## Conversation and local API

The device accepts one operation at a time. The input limit is 2,048 UTF-8 bytes and the assembled reply limit is 8,192 bytes. Send with the button or Ctrl/⌘+Enter. The page loads the device's recent turns, displays up to 20 turns while open, and resynchronizes from the device if it misses an operation. If submission times out, the page preserves the draft so you can check whether the device accepted it before retrying.

The browser and the hardware buttons use the same conversation. An authenticated client can also call the following local routes. Mutating requests require the `X-ESP32-Chat: 1` header.

| Method and path | Result |
| --- | --- |
| `POST /api/chat` | Accepts a UTF-8 plain-text body. Returns `202` when queued, `409` when busy, `408` on upload timeout, or `413` when the body exceeds the limit. |
| `GET /api/status` | Returns the current phase, model, mode, prompt, reply and any error details. A request without `after` also returns the retained `turns`. `retained: true` means the latest completed turn is in that history. Pass `?after=<revision>` for a status update or `204` when unchanged. |
| `DELETE /api/history` | Queues a reset of the shared conversation. Returns `202` when queued or `409` when busy. Check status for the final result. |

Without NVS persistence, a reboot clears the context. With persistence enabled, a failed flash write leaves the turn available in memory and displays a warning. Clearing requires a successful flash update. On the first boot with `CHAT_PERSIST_HISTORY=1` and no NVS snapshot, firmware can import adjacent user/assistant pairs from the previous SPIFFS `/chat_history.json` file up to 16 KiB. Older sketches sometimes saved only the assistant's replies, which cannot form complete pairs. The source file remains on the device. The routes above replace `/send` and `/receiveTextMessage` from earlier firmware.

## Optional audio hardware

| MAX9814 microphone | SNR9816VR_TTS module |
| :---: | :---: |
| ![MAX9814 microphone board and pin markings](docs/images/max9814.jpg) | ![SNR9816VR_TTS module and original pin description](docs/images/snr9816vr-tts.png) |

| Connection | ESP32-S3 default |
| --- | --- |
| Analog microphone output, such as MAX9814 OUT | GPIO 4 (ADC1) |
| Record button, momentary contact to GND | GPIO 6 |
| Clear button, momentary contact to GND | GPIO 7 |
| SNR9816VR_TTS RX | GPIO 17, ESP32 UART1 TX |

UART1 runs at **115200 baud, 8N1**. If upgrading from the earlier GPIO 0 and GPIO 1 wiring, move the module RX lead to GPIO 17. GPIO 18 is assigned as UART1 RX and the firmware only needs TX for playback. The pictured SNR9816VR_TTS uses a 5 V supply input and 3.3 V UART signals. Its `BAUD` pin selects 115200 when low or floating. The original pin diagram and table disagree on the RX and TX pin numbers, so verify the pinout against your module's markings or documentation. On the pictured MAX9814, the `GAIN` pin selects 60 dB when floating, 50 dB at GND and 40 dB at VDD.

Use a common ground and verify the module's power and signal levels before connecting it. Enable PSRAM for microphone builds. Press the record button once and speak for approximately three seconds. The device sends a mono 16 kHz, signed 16-bit PCM WAV to BigModel for transcription, then submits the transcription to the configured chat model. When the UART option is enabled, the firmware sends up to the first 480 UTF-8 bytes of the reply, cut at a character boundary and converted to GB2312. Playback depends on the module's supported encoding, languages and UART protocol. [BigModel speech recognition][asr] · [ESP32-S3 ADC driver][adc] · [UTF8ToGB2312][gb2312]

## Verification and troubleshooting

The ESP32-S3 reference build was checked in streaming and synchronous modes, and in asynchronous mode with microphone capture, UART speech and NVS enabled. Local tests with simulated responses covered request authentication, parsing, history, HTTP routes and browser interactions. Real replies, Wi-Fi recovery, PEAP, microphone capture and UART playback require testing with the target board and account.

| Symptom | Check |
| --- | --- |
| The IDE has no serial port | Try a USB data cable and the board's correct USB port. Run `arduino-cli board list` to check detection. |
| The sketch cannot find `ArduinoJson.h` or `UTF8ToGB2312.h` | Install the relevant library into the sketchbook used by your IDE. The second library is required only for UART speech. |
| The chat address is missing or the page does not load | Check `secrets.h`, serial output, the printed IP address and local network access. |
| The page connects but the cloud request fails | Check time synchronization, DNS and outbound HTTPS on TCP 443. For `401` or `403`, check the standard API key and model access. For `429`, check the account's quota and rate limits. |
| The microphone or speaker stays silent | Verify the audio switches, PSRAM for recording, module power and ground, GPIO assignments, UART baud rate and the TTS module's language support. |

Include the board variant, Arduino-ESP32 version, model, request mode, HTTP status and relevant redacted logs when reporting a problem. [Issue tracker][issues]

## Deployment notes

- Use the built-in HTTP interface on a trusted local network. HTTP Basic credentials and messages travel without encryption between browser and device. The device-to-BigModel connection uses certificate-validated HTTPS and requires network time and outbound Internet access.
- PEAP checks the configured CA and RADIUS certificate name, when supplied. A cold start without valid time defers PEAP certificate date checks until the device obtains network time and reconnects.
- Use deployment-specific credentials. `secrets.h` is excluded from Git. Credentials set at build time are embedded in the firmware image. For commercial deployments with a shared service key, keep that key in a managed backend instead of distributing it in device images.
- Voice input sends the recording to BigModel. Chats send the prompt and retained context. If flash persistence is enabled, conversation text also resides on the device. Account for these data flows in provisioning, privacy disclosures and device decommissioning.

## License

The project source is distributed under the [Apache License 2.0](LICENSE). When distributing compiled firmware, review the license and notice obligations for the components included in your build. BigModel API use is subject to the provider's terms and applicable pricing. [Arduino-ESP32][esp32-core] · [ArduinoJson][arduinojson] · [UTF8ToGB2312][gb2312] · [BigModel API documentation][intro]

Thanks to [JoinChang][joinchang] and the library maintainers. [Support the project][support]

[adc]: https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/peripherals/adc/adc_continuous.html
[api]: https://docs.bigmodel.cn/api-reference
[arduinojson]: https://github.com/bblanchon/ArduinoJson
[asr]: https://docs.bigmodel.cn/cn/guide/models/sound-and-video/glm-asr-2512
[esp32-core]: https://github.com/espressif/arduino-esp32
[esp32-install]: https://docs.espressif.com/projects/arduino-esp32/en/latest/installing.html
[gb2312]: https://github.com/TikaFlow/UTF8ToGB2312
[glm53]: https://docs.bigmodel.cn/cn/guide/models/text/glm-5.3
[glm54]: https://docs.bigmodel.cn/cn/guide/models/glm-5.4
[intro]: https://docs.bigmodel.cn/cn/api/introduction
[issues]: https://github.com/blueokanna/ESP32-ChatGLM/issues
[joinchang]: https://github.com/JoinChang
[jwt]: https://github.com/Ant2000/CustomJWT
[key-types]: https://docs.bigmodel.cn/cn/coding-plan/notice/api-key-management
[keys]: https://bigmodel.cn/usercenter/proj-mgmt/apikeys
[legacy]: https://github.com/blueokanna/ESP32-ChatGLM/blob/3a2b6c14fc7c70211dba445d22f2f05fa0bfb8b0/README.md
[pricing]: https://docs.bigmodel.cn/cn/guide/start/pricing
[support]: https://www.buymeacoffee.com/blueokanna
