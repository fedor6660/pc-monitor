package com.example.pcmonitor

import android.os.Bundle
import android.widget.TextView
import androidx.appcompat.app.AppCompatActivity
import java.io.DataInputStream
import java.net.Socket
import java.nio.ByteBuffer
import java.nio.ByteOrder
import kotlin.concurrent.thread

class MainActivity : AppCompatActivity() {

    private lateinit var statusText: TextView
    private lateinit var cpuText: TextView
    private lateinit var gpuText: TextView
    private lateinit var ssdText: TextView
    private lateinit var ipText: TextView

    @Volatile
    private var running = true

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContentView(R.layout.activity_main)

        statusText = findViewById(R.id.statusText)
        cpuText = findViewById(R.id.cpuText)
        gpuText = findViewById(R.id.gpuText)
        ssdText = findViewById(R.id.ssdText)
        ipText = findViewById(R.id.ipText)

        val dpm = getSystemService(DEVICE_POLICY_SERVICE) as android.app.admin.DevicePolicyManager
        val admin = android.content.ComponentName(this, AdminReceiver::class.java)
        if (dpm.isDeviceOwnerApp(packageName)) {
            dpm.setLockTaskPackages(admin, arrayOf(packageName))
            startLockTask()
        }

        thread(name = "TcpClient") {
            connectAndRead()
        }
    }

    override fun onResume() {
        super.onResume()
        val dpm = getSystemService(DEVICE_POLICY_SERVICE) as android.app.admin.DevicePolicyManager
        if (dpm.isDeviceOwnerApp(packageName)) {
            startLockTask()
        }
    }

    private fun connectAndRead() {
        while (running) {
            try {
                Socket("127.0.0.1", 8888).use { socket ->
                    runOnUiThread { statusText.text = "Connected" }
                    val input = DataInputStream(socket.getInputStream())
                    val buf = ByteArray(44)

                    while (running) {
                        input.readFully(buf)
                        parseAndShow(buf)
                    }
                }
            } catch (e: Exception) {
                runOnUiThread { statusText.text = "Reconnecting... (${e.message})" }
                Thread.sleep(2000)
            }
        }
    }

    private fun parseAndShow(buf: ByteArray) {
        val bb = ByteBuffer.wrap(buf).order(ByteOrder.LITTLE_ENDIAN)

        bb.position(2)
        val cpuTemp = bb.float
        val gpuTemp = bb.float
        val ssdTemp = bb.float

        bb.position(14)
        val localIpInt = bb.int
        val localIp = String.format(
            "%d.%d.%d.%d",
            localIpInt and 0xFF,
            (localIpInt shr 8) and 0xFF,
            (localIpInt shr 16) and 0xFF,
            (localIpInt shr 24) and 0xFF
        )

        bb.position(18)
        val publicIpBytes = ByteArray(16)
        bb.get(publicIpBytes)
        val publicIp = publicIpBytes.takeWhile { it != 0.toByte() }
            .toByteArray().toString(Charsets.UTF_8)

        runOnUiThread {
            cpuText.text = "CPU: %.1f°C".format(cpuTemp)
            gpuText.text = "GPU: %.1f°C".format(gpuTemp)
            ssdText.text = "SSD: %.1f°C".format(ssdTemp)
            ipText.text = "Local: $localIp  Public: $publicIp"
        }
    }

    override fun onDestroy() {
        super.onDestroy()
        running = false
    }
}