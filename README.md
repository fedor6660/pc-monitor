# PC Monitor on Nokia G10

Ретро-монитор ресурсов ПК на базе старого смартфона Nokia G10.

## Что это

C++ сервер на ПК читает температуры GPU (NVAPI) и SSD (SATA SMART), шлёт бинарный пакет по TCP. Android-приложение на G10 принимает его через `adb reverse` по USB и показывает на экране.

## Схема

## Компоненты

- **pc/** — C++ сервер (Visual Studio 2022)
- **android/** — Android-приложение (Kotlin, Android Studio)

## Протокол (44 байта, little-endian)

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | version (0x01) |
| 1 | 1 | type (0x01 = telemetry) |
| 2 | 4 | cpu_temp (float) |
| 6 | 4 | gpu_temp (float) |
| 10 | 4 | ssd_temp (float) |
| 14 | 4 | local_ip (uint32) |
| 18 | 16 | public_ip (char[16]) |
| 34 | 8 | timestamp_ms (uint64) |
| 42 | 2 | checksum (CRC16) |

## Как запустить

1. Подключи G10 по USB, включи USB-отладку.
2. Собери `pc/` в Visual Studio (Release).
3. Запусти `start.bat` от имени администратора.
4. На G10 открой приложение `PCMonitor`.

## Ограничения

- CPU через WMI даёт фиктивные значения
- Работает с NVIDIA GPU (NVAPI) и SATA SSD (SMART)
- `adb reverse` нужно выполнять после переподключения USB

## Лицензия

MIT
