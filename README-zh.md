# ESP32 ChatGLM

[English](README.md)

ESP32 ChatGLM 是面向 ESP32-S3 的固件，提供局域网浏览器对话界面。设备通过 HTTPS 请求智谱开放平台标准 API，模型推理在云端完成，浏览器通过局域网访问设备。

默认模型为 **GLM-5.3**（`glm-5.3`）。截至 2026 年 12 月 1 日，它是智谱标准对话补全 API 文档列出的最新旗舰模型。智谱已向 GLM Coding Plan 用户开放 GLM-5.4，标准模型 API 尚待开放。部署时应使用具备所选模型权限的标准 API 密钥，并核对账户的当前计费与配额。 [GLM-5.3][glm53] · [对话补全][chat-api] · [GLM-5.4 开放状态][glm54] · [Coding Plan 常见问题][coding-faq] · [API 定价][pricing]

## 功能范围

| 功能 | 固件行为 |
| --- | --- |
| 网页对话 | 密码保护的响应式界面，支持浅色与深色主题、UTF-8 字节计数和快捷键发送。页面资源均由设备提供。 |
| 调用方式 | 默认使用流式调用并逐步显示回复。也可配置为同步补全或异步提交后轮询。 |
| 对话上下文 | 每台设备使用一个共享会话，最多保留最近四轮已完成的问答，序列化历史上限为 8 KiB。可选闪存持久化。 |
| 语音输入 | 可选模拟麦克风录音，通过 `glm-asr-2512` 转写，转写文本进入同一个对话流程。 |
| 语音输出 | 可选 SNR9816VR_TTS 兼容模块，通过 UART 和 GB2312 播报麦克风输入对应的回复。 |

## 编译和烧录

参考构建使用 **ESP32-S3 Dev Module** 板卡配置，闪存为 16 MB，PSRAM 使用 OPI，对应项目使用的 YD-ESP32-S3-N16R8 硬件规格。请按实际板卡设置闪存、PSRAM 和分区方案。参考软件版本为 Arduino-ESP32 **3.3.13**、ArduinoJson **7.4.3**，启用 UART 播报时安装 UTF8ToGB2312 **1.3.10**。

1. 安装 Arduino IDE 2 或 Arduino CLI。在 Arduino IDE 的「附加开发板管理器网址」中添加 `https://espressif.github.io/arduino-esp32/package_esp32_index.json`。在开发板管理器安装 Espressif Systems 的 `esp32`，在库管理器安装 `ArduinoJson`。 [Arduino-ESP32 安装指南][esp32-install]
2. 将 [`ChatGLM/secrets.example.h`](ChatGLM/secrets.example.h) 复制为 `ChatGLM/secrets.h`。填写 `CHAT_WIFI_SSID`、`CHAT_WIFI_PASSWORD`、`CHAT_BIGMODEL_API_KEY` 和 `CHAT_WEB_PASSWORD`。网页密码须由 12–64 个不含空格的可见 ASCII 字符组成。PEAP 网络须配置 `CHAT_WIFI_IDENTITY`，并在 `CHAT_WIFI_PEAP_CA` 中填写网络管理员提供的 PEM CA 证书。已知 RADIUS 证书名称时，将其填入 `CHAT_WIFI_PEAP_DOMAIN`。模板包含两组可选的备用配置。 [智谱 API 密钥管理][keys]
3. 打开 [`ChatGLM/ChatGLM.ino`](ChatGLM/ChatGLM.ino)，选择开发板和串口后烧录。以 **115200 波特率**打开串口监视器。使用 ESP32-S3 原生 USB 查看串口输出时，启用 **USB CDC On Boot**。
4. 从同一局域网访问设备打印的网址，格式为 `http://<设备 IP>:9898/`。用户名为 `chat`，密码为 `CHAT_WEB_PASSWORD`。

在仓库根目录执行以下命令，可通过 Arduino CLI 编译参考配置。

```bash
arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core install esp32:esp32@3.3.13 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli lib install ArduinoJson@7.4.3
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc ChatGLM
```

主要设置位于 [`chatconfig.h`](ChatGLM/chatconfig.h)。

| 设置项 | 默认值 | 说明 |
| --- | --- | --- |
| `Model` | `glm-5.3` | 标准 API 模型 ID。切换模型时，请核对新模型是否支持所选调用方式。 |
| `CHAT_MODE` | `Streaming` | 可选 `Streaming`、`Sync` 或 `Async`。网页显示当前配置的模型和调用方式。 |
| `SystemPrompt` | 简明的多语言助手指令 | 可选系统消息。设为空字符串可省略。 |
| `MaxTokens` | `2048` | 云端输出预算。GLM-5.3 按模型要求启用思考功能，并使用 `reasoning_effort: low`。 |
| `CHAT_PERSIST_HISTORY` | `0` | 设为 `1` 后，最近的问答会保存在设备 NVS 分区。 |
| `CHAT_ENABLE_MIC` / `CHAT_ENABLE_UART_TTS` | `0` / `0` | 分别设为 `1` 可启用对应硬件功能。UART 播报依赖 `UTF8ToGB2312` 库。 |

## 对话和局域网接口

设备同一时间处理一个操作。输入上限为 2,048 个 UTF-8 字节，组装后的回复上限为 8,192 字节。可使用按钮或 Ctrl/⌘+Enter 发送。网页加载设备保留的最近问答，打开期间最多显示 20 轮。漏过设备操作时，网页会重新同步历史。提交超时会保留草稿，便于确认设备是否已受理再决定是否重试。

网页与硬件按键共用同一设备会话。通过身份验证的客户端也可以调用以下局域网接口。写入类请求须携带 `X-ESP32-Chat: 1` 请求头。

| 方法和路径 | 响应 |
| --- | --- |
| `POST /api/chat` | 接收 UTF-8 纯文本。已入队返回 `202`，设备忙返回 `409`，上传超时返回 `408`，超出输入上限返回 `413`。 |
| `GET /api/status` | 返回当前阶段、模型、调用方式、用户消息、回复及错误信息。省略 `after` 时同时返回历史 `turns`。`retained: true` 表示最新完成的问答已进入历史。传入 `?after=<revision>` 获取状态更新，状态无变化时返回 `204`。 |
| `DELETE /api/history` | 请求清除共享会话。入队时返回 `202`，设备忙时返回 `409`。通过状态接口确认最终结果。 |

未启用 NVS 持久化时，重启会清空对话上下文。启用后，写入闪存失败时会保留本轮内存记录并在网页提示。清除操作须成功更新闪存，失败时设备会保留当前会话。NVS 快照不存在时，固件可从不超过 16 KiB 的旧版 SPIFFS 文件 `/chat_history.json` 导入相邻的完整问答对，迁移后保留原文件。上表中的接口替代旧版的 `/send` 和 `/receiveTextMessage`。

## 可选音频硬件

| 硬件连接 | ESP32-S3 默认引脚 |
| --- | --- |
| 模拟麦克风输出，例如 MAX9814 OUT | GPIO 4（ADC1） |
| 录音按键，按下接通 GND | GPIO 6 |
| 清除会话按键，按下接通 GND | GPIO 7 |
| SNR9816VR_TTS RX | GPIO 17（ESP32 UART1 TX） |

UART1 使用 **115200 波特率、8N1**。从旧版 GPIO 0 和 GPIO 1 接线更新时，将模块 RX 接至 GPIO 17。GPIO 18 分配为 UART1 RX，固件通过 TX 发送播报命令。

各模块应共地，接线前须确认模块供电与信号电平。录音配置应启用 PSRAM。按下录音键一次后，请在约三秒内说话。设备将单声道、16 kHz、16 位有符号 PCM WAV 上传至智谱开放平台进行转写，再将转写文本提交给所配置的对话模型。启用 UART 播报后，固件从回复开头最多取 480 个 UTF-8 字节，在完整字符边界截取后转换为 GB2312。实际播报取决于模块的编码、语言和串口协议支持。 [智谱语音识别][asr] · [ESP32-S3 ADC 驱动][adc] · [UTF8ToGB2312][gb2312]

## 部署与技术支持

- 设备的 HTTP 界面适用于可信局域网。浏览器与设备之间的 HTTP Basic 凭据和对话内容以明文传输。设备到智谱的连接使用校验证书的 HTTPS，需要网络授时和互联网出站访问。
- PEAP 校验所配置的 CA 和已填写的 RADIUS 证书名称。在设备冷启动且时钟未同步时，PEAP 证书有效期检查会推迟到授时后的下一次连接。
- 按部署环境配置独立凭据。`secrets.h` 已排除在 Git 跟踪之外。构建时配置的凭据会进入固件镜像。商业部署若使用统一服务密钥，应由部署方后端保管该密钥，避免随设备镜像分发。
- 使用语音输入时，录音会发送至智谱。对话请求会发送本轮消息及保留的上下文。启用闪存持久化后，对话文本也会保存在设备上。设备配置、隐私告知和退役处理应覆盖这些数据流向。
- 参考 ESP32-S3 配置已完成流式、同步和异步构建。异步构建同时启用了麦克风、UART 播报和 NVS 持久化。本地测试使用模拟响应，覆盖响应解析、历史记录、HTTP 路由和浏览器交互。
- 交付前应使用目标板卡、网络和账户完成验收，覆盖首次授时、Wi-Fi 断线恢复、已启用的智谱调用模式、中英文多轮对话、清除会话，以及已启用的语音硬件。云端联测、PEAP 和硬件验证需要对应设备、网络和凭据。

网页无法访问时，请检查串口输出的 IP、局域网连通性和网页密码。HTTPS 调用失败时，请检查网络授时、DNS 和出站 TCP 443。智谱返回 `401` 或 `403` 时，请核查 API 密钥与模型权限。返回 `429` 时，请核查账户配额和限流规则。提交问题时，请提供板卡型号、Arduino-ESP32 版本、模型、调用方式、HTTP 状态码及脱敏后的相关串口日志。 [问题跟踪][issues]

## 许可证

本项目源码采用 [Apache License 2.0](LICENSE)。分发编译后的固件时，应核对构建中所包含组件的许可和版权声明要求。智谱开放平台 API 的使用遵循服务提供方的条款与计费规则。 [Arduino-ESP32][esp32-core] · [ArduinoJson][arduinojson] · [UTF8ToGB2312][gb2312] · [智谱开放平台 API 文档][intro]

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
