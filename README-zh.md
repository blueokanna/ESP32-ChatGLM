# ESP32 ChatGLM

[English](README.md)

ESP32 ChatGLM 将 ESP32-S3 变成一台局域网对话设备。手机或电脑通过 Wi-Fi 打开设备网页即可和 GLM 对话。固件提供网页和会话管理，智谱开放平台 API 负责模型推理。接入 MAX9814 麦克风和 SNR9816VR_TTS 模块后，还可以使用语音输入和播报。

| 硬件原型 | 网页界面 |
| :---: | :---: |
| ![原项目照片，ESP32-S3 与可选音频模块安装在面包板上](docs/images/esp32-chatglm-prototype.jpg) | ![ESP32 ChatGLM 深色主题下的对话页面](docs/images/web-chat.png) |
| 原项目硬件照片。新版接线请以本文的引脚表为准。 | 当前网页在本地浏览器运行时的截图，回复为模拟数据。 |

固件默认使用 **GLM-5.3**（`glm-5.3`）流式回复。截至 2026 年 12 月 1 日，智谱已向 GLM Coding Plan 开放 GLM-5.4，标准模型 API 尚待开放。请使用具备所选模型权限的标准 API 密钥。 [GLM-5.3][glm53] · [GLM-5.4 开放状态][glm54] · [API 定价][pricing]

## 功能范围

| 功能 | 固件行为 |
| --- | --- |
| 网页对话 | 密码保护的响应式界面，支持浅色与深色主题、UTF-8 字节计数和快捷键发送。页面资源均由设备提供。 |
| 调用方式 | 默认使用流式调用并逐步显示回复。也可配置为同步补全或异步提交后轮询。 |
| 对话上下文 | 每台设备使用一个共享会话，最多保留最近四轮已完成的问答，序列化历史上限为 8 KiB。可选闪存持久化。 |
| 语音输入 | 可选模拟麦克风录音，通过 `glm-asr-2512` 转写，转写文本进入同一个对话流程。 |
| 语音输出 | 可选 SNR9816VR_TTS 兼容模块，通过 UART 和 GB2312 播报麦克风输入对应的回复。 |

## 快速上手

准备一块 ESP32-S3 开发板、一根支持数据传输的 USB 线、可访问互联网的 Wi-Fi，以及智谱标准 API 密钥。参考板卡为 **YD-ESP32-S3-N16R8**，配有 16 MB 闪存和 OPI PSRAM。仅使用网页对话时，开发板即可独立工作。 [智谱 API 密钥管理][keys]

1. 在 Arduino IDE 2 的「附加开发板管理器网址」中添加 `https://espressif.github.io/arduino-esp32/package_esp32_index.json`。在开发板管理器安装 **esp32 by Espressif Systems 3.3.13**，在库管理器安装 **ArduinoJson 7.4.3**。启用 UART 播报时再安装 **UTF8ToGB2312 1.3.10**。 [Arduino-ESP32 安装指南][esp32-install]
2. 将 [`ChatGLM/secrets.example.h`](ChatGLM/secrets.example.h) 复制为 `ChatGLM/secrets.h`。填写 `CHAT_WIFI_SSID`、`CHAT_WIFI_PASSWORD`、`CHAT_BIGMODEL_API_KEY` 和 `CHAT_WEB_PASSWORD`。直接填入平台发放的 API 密钥，固件会添加 `Bearer` 前缀。网页密码须由 12–64 个不含空格的可见 ASCII 字符组成。
3. 打开 [`ChatGLM/ChatGLM.ino`](ChatGLM/ChatGLM.ino)，按下表选择开发板设置和已连接的串口，然后烧录。以 **115200 波特率**打开串口监视器。使用板载原生 USB 查看串口输出时，启用 **USB CDC On Boot**。
4. 串口监视器显示 `Chat interface: http://<设备 IP>:9898/` 后，从同一局域网打开该地址。使用用户名 `chat` 和 `CHAT_WEB_PASSWORD` 登录并发送一条短消息。首次调用云端接口前，设备可能需要等待网络授时。

![Arduino IDE 选中 ESP32S3 Dev Module](docs/images/esp32-board-selection.png)

| Arduino IDE 设置 | 参考值 |
| --- | --- |
| Board | ESP32S3 Dev Module |
| Flash Size | 16MB (128Mb) |
| PSRAM | OPI PSRAM |
| USB CDC On Boot | 使用原生 USB 时设为 Enabled |
| Partition Scheme | 8M with spiffs (3MB APP/1.5MB SPIFFS) |

请按实际板卡设置闪存容量和 PSRAM 类型。参考分区方案沿用原项目的 Arduino IDE 设置。升级时如需保留 NVS 和迁移 SPIFFS 历史记录，请关闭 **Erase All Flash Before Sketch Upload**，并沿用设备原有的分区布局。`8M with spiffs` 和 `Default 4MB with spiffs` 的 SPIFFS 分区偏移不同。

<details>
<summary>使用 Arduino CLI 编译</summary>

按第 2 步创建 `ChatGLM/secrets.h` 后，在仓库根目录执行以下命令。

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.13 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install ArduinoJson@7.4.3
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,PartitionScheme=default_8MB ChatGLM
```

</details>

## 配置

在 `ChatGLM/secrets.h` 中设置 `CHAT_` 开关，在 [`ChatGLM/chatconfig.h`](ChatGLM/chatconfig.h) 中修改 `Model`、`MaxTokens` 和引脚等设置。

| 设置项 | 默认值 | 说明 |
| --- | --- | --- |
| `Model` | `glm-5.3` | 标准 API 模型 ID。切换模型时，请核对新模型是否支持所选调用方式。 |
| `CHAT_MODE` | `Streaming` | 可选 `Streaming`、`Sync` 或 `Async`。网页显示当前配置的模型和调用方式。 |
| `SystemPrompt` | 简明的多语言助手指令 | 可选系统消息。设为空字符串可省略。 |
| `MaxTokens` | `2048` | 云端输出预算。GLM-5.3 按模型要求启用思考功能，并使用 `reasoning_effort: low`。 |
| `CHAT_PERSIST_HISTORY` | `0` | 设为 `1` 后，最近的问答会保存在设备 NVS 分区。 |
| `CHAT_ENABLE_MIC` / `CHAT_ENABLE_UART_TTS` | `0` / `0` | 分别设为 `1` 可启用对应硬件功能。UART 播报依赖 `UTF8ToGB2312` 库。 |

PEAP 网络须配置 `CHAT_WIFI_IDENTITY`，并在 `CHAT_WIFI_PEAP_CA` 中填入网络管理员提供的 PEM CA 证书。已知 RADIUS 服务器证书名称时，将其填入 `CHAT_WIFI_PEAP_DOMAIN`。凭据模板包含两组可选的备用 Wi-Fi 配置。

流式和同步调用使用 `POST /chat/completions`。异步调用向 `POST /async/chat/completions` 提交请求，再通过 `GET /async-result/{id}` 查询结果。麦克风转写使用 `POST /audio/transcriptions`。以上路径均基于 `https://open.bigmodel.cn/api/paas/v4`。 [智谱 API 参考][api]

### 从 CustomJWT 版本升级

当前固件使用 `Authorization: Bearer <API 密钥>` 鉴权。Arduino 构建无需安装 CustomJWT。Coding Plan 使用独立的密钥和端点。 [智谱鉴权文档][intro] · [API 密钥管理规则][key-types]

原项目的修改版 [`CustomJWT.h`](CustomJWT.h) 已保留，供维护旧版固件时查阅。Arduino 库管理器发布的 CustomJWT 2.1.2 仍在 `alg` 字段冒号后写入空格，且缺少智谱旧版 JWT 所需的 `sign_type: SIGN`。该空格会改变编码后的头部字节。恢复的头文件保留原实现，其中包括缺少长度检查的缓冲区写入，适合用于历史版本对照。 [CustomJWT 上游项目][jwt] · [原项目设置说明][legacy]

## 对话和局域网接口

设备同一时间处理一个操作。输入上限为 2,048 个 UTF-8 字节，组装后的回复上限为 8,192 字节。可使用按钮或 Ctrl/⌘+Enter 发送。网页加载设备保留的最近问答，打开期间最多显示 20 轮。漏过设备操作时，网页会重新同步历史。提交超时会保留草稿，便于确认设备是否已受理再决定是否重试。

网页与硬件按键共用同一设备会话。通过身份验证的客户端也可以调用以下局域网接口。写入类请求须携带 `X-ESP32-Chat: 1` 请求头。

| 方法和路径 | 响应 |
| --- | --- |
| `POST /api/chat` | 接收 UTF-8 纯文本。已入队返回 `202`，设备忙返回 `409`，上传超时返回 `408`，超出输入上限返回 `413`。 |
| `GET /api/status` | 返回当前阶段、模型、调用方式、用户消息、回复及错误信息。省略 `after` 时同时返回历史 `turns`。`retained: true` 表示最新完成的问答已进入历史。传入 `?after=<revision>` 获取状态更新，状态无变化时返回 `204`。 |
| `DELETE /api/history` | 请求清除共享会话。入队时返回 `202`，设备忙时返回 `409`。通过状态接口确认最终结果。 |

未启用 NVS 持久化时，重启会清空对话上下文。启用后，写入闪存失败时会保留本轮内存记录并在网页提示。清除操作须成功更新闪存。首次以 `CHAT_PERSIST_HISTORY=1` 启动且没有 NVS 快照时，固件可从不超过 16 KiB 的旧版 SPIFFS 文件 `/chat_history.json` 导入相邻的完整问答对。旧版有时只保存助手回复，这类记录无法配对。迁移后保留原文件。上表中的接口替代旧版的 `/send` 和 `/receiveTextMessage`。

## 可选音频硬件

| MAX9814 麦克风 | SNR9816VR_TTS 模块 |
| :---: | :---: |
| ![MAX9814 麦克风模块及引脚标识](docs/images/max9814.jpg) | ![SNR9816VR_TTS 模块及原始引脚说明](docs/images/snr9816vr-tts.png) |

| 硬件连接 | ESP32-S3 默认引脚 |
| --- | --- |
| 模拟麦克风输出，例如 MAX9814 OUT | GPIO 4（ADC1） |
| 录音按键，按下接通 GND | GPIO 6 |
| 清除会话按键，按下接通 GND | GPIO 7 |
| SNR9816VR_TTS RX | GPIO 17（ESP32 UART1 TX） |

UART1 使用 **115200 波特率、8N1**。从旧版 GPIO 0 和 GPIO 1 接线升级时，将模块 RX 接至 GPIO 17。GPIO 18 分配为 UART1 RX，播报只需要 TX。图中 SNR9816VR_TTS 模块采用 5 V 供电、3.3 V UART 信号，`BAUD` 引脚拉低或悬空时使用 115200。原图和配套表格的 RX、TX 针脚编号不一致，接线时请核对实物标识或对应模块的手册。图中 MAX9814 的 `GAIN` 引脚悬空时为 60 dB，接 GND 时为 50 dB，接 VDD 时为 40 dB。

各模块应共地，接线前须确认模块供电与信号电平。录音配置应启用 PSRAM。按下录音键一次后，请在约三秒内说话。设备将单声道、16 kHz、16 位有符号 PCM WAV 上传至智谱开放平台进行转写，再将转写文本提交给所配置的对话模型。启用 UART 播报后，固件从回复开头最多取 480 个 UTF-8 字节，在完整字符边界截取后转换为 GB2312。实际播报取决于模块的编码、语言和串口协议支持。 [智谱语音识别][asr] · [ESP32-S3 ADC 驱动][adc] · [UTF8ToGB2312][gb2312]

## 验证与故障排查

参考 ESP32-S3 配置已通过流式和同步构建，以及启用麦克风、UART 播报和 NVS 持久化的异步构建。本地模拟测试覆盖请求鉴权、响应解析、历史记录、HTTP 路由和浏览器交互。真实模型回复、Wi-Fi 断线恢复、PEAP、麦克风采集和 UART 播放需要使用目标板卡和账户验证。

| 现象 | 检查项 |
| --- | --- |
| IDE 未显示串口 | 检查 USB 线是否支持数据传输，以及开发板所用的 USB 口。可运行 `arduino-cli board list` 查看检测结果。 |
| 找不到 `ArduinoJson.h` 或 `UTF8ToGB2312.h` | 在当前 IDE 使用的 sketchbook 安装对应库。第二个库只在启用 UART 播报时需要。 |
| 串口未打印网页地址，或网页打不开 | 检查 `secrets.h`、串口输出、设备 IP 和局域网连通性。 |
| 网页可打开，但云端调用失败 | 检查网络授时、DNS 和出站 TCP 443。遇到 `401` 或 `403` 时检查标准 API 密钥及模型权限，遇到 `429` 时检查配额和限流。 |
| 麦克风或扬声器无响应 | 检查音频开关、录音所需的 PSRAM、模块供电和共地、引脚、波特率以及播报模块支持的语言。 |

提交问题时，请提供板卡型号、Arduino-ESP32 版本、模型、调用方式、HTTP 状态码及脱敏后的相关串口日志。 [问题跟踪][issues]

## 部署说明

- 设备的 HTTP 界面适用于可信局域网。浏览器与设备之间的 HTTP Basic 凭据和对话内容以明文传输。设备到智谱的连接使用校验证书的 HTTPS，需要网络授时和互联网出站访问。
- PEAP 校验所配置的 CA 和已填写的 RADIUS 证书名称。在设备冷启动且时钟未同步时，PEAP 证书有效期检查会推迟到授时后的下一次连接。
- 按部署环境配置独立凭据。`secrets.h` 已排除在 Git 跟踪之外。构建时配置的凭据会进入固件镜像。商业部署若使用统一服务密钥，应由部署方后端保管该密钥，避免随设备镜像分发。
- 使用语音输入时，录音会发送至智谱。对话请求会发送本轮消息及保留的上下文。启用闪存持久化后，对话文本也会保存在设备上。设备配置、隐私告知和退役处理应覆盖这些数据流向。

## 许可证

本项目源码采用 [Apache License 2.0](LICENSE)。分发编译后的固件时，应核对构建中所包含组件的许可和版权声明要求。智谱开放平台 API 的使用遵循服务提供方的条款与计费规则。 [Arduino-ESP32][esp32-core] · [ArduinoJson][arduinojson] · [UTF8ToGB2312][gb2312] · [智谱开放平台 API 文档][intro]

感谢 [JoinChang][joinchang] 和各位库维护者。 [支持项目][support]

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
[legacy]: https://github.com/blueokanna/ESP32-ChatGLM/blob/3a2b6c14fc7c70211dba445d22f2f05fa0bfb8b0/README-zh.md
[pricing]: https://docs.bigmodel.cn/cn/guide/start/pricing
[support]: https://www.buymeacoffee.com/blueokanna
