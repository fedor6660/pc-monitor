#define _WINSOCK_DEPRECATED_NO_WARNINGS

#include <iostream>
#include <WinSock2.h>
#include <WS2tcpip.h>
#include <iphlpapi.h>
#include <vector>
#include <string>
#include <windows.h>
#include <clocale>
#include <chrono>
#include <thread>
#include <cstring>
#include "protocol.h"
#include <wbemidl.h>
#include <comdef.h>
#include <msclr\marshal_cppstd.h>
#include <winioctl.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "wbemuuid.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

#using <LibreHardwareMonitorLib.dll>
using namespace LibreHardwareMonitor::Hardware;
using namespace System;

std::string getLocalIP()
{
    char hostname[256];
    if (gethostname(hostname, sizeof(hostname)) == SOCKET_ERROR)
    {
        std::cerr << "Ошибка получения имени хоста: " << WSAGetLastError() << std::endl;
        return "";
    }

    addrinfo hints = {};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* result = nullptr;
    if (getaddrinfo(hostname, nullptr, &hints, &result) != 0)
    {
        std::cerr << "Ошибка получения адреса: " << WSAGetLastError() << std::endl;
        return "";
    }

    std::string localIP;
    for (addrinfo* ptr = result; ptr != nullptr; ptr = ptr->ai_next)
    {
        sockaddr_in* sockaddr_ipv4 = reinterpret_cast<sockaddr_in*>(ptr->ai_addr);
        char ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &sockaddr_ipv4->sin_addr, ip, sizeof(ip));
        localIP = ip;
        break;
    }

    freeaddrinfo(result);
    return localIP;
}

float getCpuTempLHM() {
    try {
        Computer^ computer = gcnew Computer();
        computer->IsCpuEnabled = true;
        computer->Open();

        float temp = -1.0f;

        for each(IHardware ^ hardware in computer->Hardware) {
            hardware->Update();

            for each(ISensor ^ sensor in hardware->Sensors) {
                if (sensor->SensorType == SensorType::Temperature) {
                    float v = (float)sensor->Value.GetValueOrDefault(-1.0f);
                    if (v > 0 && v < 120) {
                        temp = v;
                        break;
                    }
                }
            }
            if (temp > 0) break;
        }

        computer->Close();
        return temp;
    }
    catch (Exception^ e) {
        return -1.0f;
    }
}

typedef void* (*NvAPI_QueryInterface_t)(unsigned int);
typedef int (*NvAPI_Initialize_t)();
typedef int (*NvAPI_EnumPhysicalGPUs_t)(void* handles[64], unsigned int* count);
typedef int (*NvAPI_GPU_GetThermalSettings_t)(void* handle, unsigned int sensorIndex, void* thermal);

struct NV_GPU_THERMAL_SENSOR {
    int controller;
    int defaultMinTemp;
    int defaultMaxTemp;
    int currentTemp;
    int target;
};

struct NV_GPU_THERMAL_SETTINGS_V2 {
    unsigned int version;
    unsigned int count;
    NV_GPU_THERMAL_SENSOR sensor[3];
};

float getGpuTemp()
{
    HMODULE hMod = LoadLibraryExW(L"nvapi64.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!hMod) return -1.0f;

    auto query = (NvAPI_QueryInterface_t)GetProcAddress(hMod, "nvapi_QueryInterface");
    if (!query) { FreeLibrary(hMod); return -1.0f; }

    auto pInit = (NvAPI_Initialize_t)query(0x0150E828);
    auto pEnum = (NvAPI_EnumPhysicalGPUs_t)query(0xE5AC921F);
    auto pGetThermal = (NvAPI_GPU_GetThermalSettings_t)query(0xE3640A56);

    if (!pInit || !pEnum || !pGetThermal || pInit() != 0) {
        FreeLibrary(hMod);
        return -1.0f;
    }

    void* gpus[64] = {};
    unsigned int count = 0;
    if (pEnum(gpus, &count) != 0 || count == 0) {
        FreeLibrary(hMod);
        return -1.0f;
    }

    NV_GPU_THERMAL_SETTINGS_V2 thermal = {};
    thermal.version = (2U << 16) | sizeof(NV_GPU_THERMAL_SETTINGS_V2);
    thermal.count = 3;
    thermal.sensor[0].controller = 0;
    thermal.sensor[0].target = 1;

    float temp = -1.0f;
    if (pGetThermal(gpus[0], 0, &thermal) == 0 && thermal.count > 0) {
        int t = thermal.sensor[0].currentTemp;
        if (t > 0 && t < 150) temp = (float)t;
    }

    FreeLibrary(hMod);
    return temp;
}

float getSsdTemp()
{
    HANDLE hDevice = CreateFileW(
        L"\\\\.\\PhysicalDrive0",
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
    );

    if (hDevice == INVALID_HANDLE_VALUE) {
        std::cerr << "[SSD] CreateFile failed, err=" << GetLastError() << "\n";
        return -1.0f;
    }

    SENDCMDINPARAMS scip = {};
    scip.cBufferSize = 512;
    scip.bDriveNumber = 0;
    scip.irDriveRegs.bCommandReg = 0xB0;
    scip.irDriveRegs.bFeaturesReg = 0xD0;
    scip.irDriveRegs.bSectorCountReg = 1;
    scip.irDriveRegs.bSectorNumberReg = 1;
    scip.irDriveRegs.bCylLowReg = 0x4F;
    scip.irDriveRegs.bCylHighReg = 0xC2;
    scip.irDriveRegs.bDriveHeadReg = 0xA0;

    BYTE buffer[1024] = {};
    DWORD bytesReturned = 0;

    BOOL ok = DeviceIoControl(
        hDevice,
        SMART_RCV_DRIVE_DATA,
        &scip, sizeof(scip),
        buffer, sizeof(buffer),
        &bytesReturned,
        NULL
    );

    if (!ok) {
        std::cerr << "[SSD] DeviceIoControl failed, err=" << GetLastError() << "\n";
        CloseHandle(hDevice);
        return -1.0f;
    }

    CloseHandle(hDevice);

    BYTE* attrData = buffer + 16;
    for (int i = 0; i < 30; ++i) {
        BYTE* attr = attrData + i * 12;
        BYTE attrId = attr[2];
        if (attrId == 194 || attrId == 190) {
            std::cerr << "[SSD] found attr " << (int)attrId
                << " temp=" << (int)attr[7] << "\n";
            return (float)attr[7];
        }
    }

    std::cerr << "[SSD] attr 194/190 not found\n";
    return -1.0f;
}

int main()
{
    SetConsoleOutputCP(CP_UTF8);
    setlocale(LC_ALL, "Russian");

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0)
    {
        std::cerr << "Ошибка инициализации Winsock: " << WSAGetLastError() << std::endl;
        return 1;
    }

    std::cout << "мониторинг ресурсов пк\n";
    std::string localIP = getLocalIP();
    std::cout << "ip_addres: " << localIP << "\n";

    SOCKET listenSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSock == INVALID_SOCKET) {
        std::cerr << "socket() failed: " << WSAGetLastError() << "\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr = {};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = inet_addr("127.0.0.1");
    serverAddr.sin_port = htons(8888);

    if (bind(listenSock, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "bind() failed: " << WSAGetLastError() << "\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }

    if (listen(listenSock, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "listen() failed: " << WSAGetLastError() << "\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }

    std::cout << "TCP server listening on 127.0.0.1:8888\n";
    std::cout << "Waiting for client...\n";

    SOCKET clientSock = accept(listenSock, nullptr, nullptr);
    if (clientSock == INVALID_SOCKET) {
        std::cerr << "accept() failed: " << WSAGetLastError() << "\n";
        closesocket(listenSock);
        WSACleanup();
        return 1;
    }

    std::cout << "Client connected!\n";

    while (true) {
        TelemetryPacket pkt = {};
        pkt.version = 0x01;
        pkt.type = 0x01;
        pkt.cpu_temp = getCpuTempLHM();
        pkt.gpu_temp = getGpuTemp();
        pkt.ssd_temp = getSsdTemp();

        in_addr addr;
        inet_pton(AF_INET, localIP.c_str(), &addr);
        pkt.local_ip = addr.s_addr;

        strcpy_s(pkt.public_ip, "0.0.0.0");

        pkt.timestamp_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()
        ).count();

        pkt.checksum = crc16(reinterpret_cast<const uint8_t*>(&pkt), 42);

        int sent = send(clientSock, reinterpret_cast<const char*>(&pkt), sizeof(pkt), 0);
        if (sent == SOCKET_ERROR) {
            std::cerr << "send() failed: " << WSAGetLastError() << "\n";
            break;
        }

        std::cout << "Sent " << sent << " bytes | CPU=" << pkt.cpu_temp
            << " GPU=" << pkt.gpu_temp << " SSD=" << pkt.ssd_temp << "\n";

        Sleep(1000);
    }

    closesocket(clientSock);
    closesocket(listenSock);
    WSACleanup();
    return 0;
}