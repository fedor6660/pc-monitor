# PC Monitor on Nokia G10

Ретро-монитор ресурсов ПК на базе старого смартфона Nokia G10.

## Что это

C++ сервер на ПК читает температуры CPU (LibreHardwareMonitor), GPU (NVAPI) и SSD (SATA SMART), шлёт бинарный пакет по TCP. Android-приложение на G10 принимает его через `adb reverse` по USB и показывает на экране.

## Схема
┌──────────────────────────────────────────────────────────┐
│ ПК (Windows) │
│ │
│ ┌──────────────┐ ┌──────────────┐ ┌────────────────┐ │
│ │ CPU (LHM) │ │ GPU (NVAPI) │ │ SSD (SMART) │ │
│ └──────┬───────┘ └──────┬───────┘ └───────┬────────┘ │
│ └─────────────────┼──────────────────┘ │
│ ▼ │
│ ┌──────────────────┐ │
│ │ TelemetryPacket │ 44 байта, CRC16 │
│ │ (little-endian) │ │
│ └────────┬─────────┘ │
│ ▼ │
│ ┌──────────────────┐ │
│ │ TCP server │ 127.0.0.1:8888 │
│ └────────┬─────────┘ │
└──────────────────────────┼──────────────────────────────┘
│
│ USB + adb reverse tcp:8888 tcp:8888
▼
┌──────────────────────────────────────────────────────────┐
│ Nokia G10 (Android 11) │
│ │
│ ┌──────────────┐ ┌──────────────────┐ │
│ │ TCP client │───▶│ MainActivity.kt │ │
│ └──────────────┘ └────────┬─────────┘ │
│ ▼ │
│ CPU / GPU / SSD / IP │
│ (TextView, kiosk-режим) │
└──────────────────────────────────────────────────────────┘

**Поток данных:** датчики ПК → `TelemetryPacket` (44 байта) → TCP-сервер → `adb reverse` по USB → Android-клиент → экран G10.

## Компоненты

- **pc/** — C++ сервер (Visual Studio 2022, C++/CLI для LHM)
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
2. Собери `pc/` в Visual Studio (Release, x64).
3. Для CPU: положи `LibreHardwareMonitorLib.dll` и все зависимости из архива LibreHardwareMonitor рядом с `for mobile.exe`.
4. Запусти `start.bat` от имени администратора.
5. На G10 открой приложение `PCMonitor` (или оно откроется само после перезагрузки).

## Ограничения

- CPU читается через LibreHardwareMonitor — нужны права администратора и DLL рядом с exe
- GPU — только NVIDIA (NVAPI)
- SSD — SATA SMART (атрибут 194/190)
- `adb reverse` нужно выполнять после переподключения USB

## Лицензия

MIT
