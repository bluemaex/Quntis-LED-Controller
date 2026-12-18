# What

What is it? It's a DIY remote controller for the Quntis Monitor Light Bar PRO+ (Typenr.: LI-HY-208-BK). For the LI-HY-0214 (ScreenLinear Glow), see [LI-HY-0214](#li-hy-0214-screenlinear-glow-native-esp-idf-component). This light bar can be used to lit the desk in front of your monitor. It comes with a remote controller to turn it on/off and control the dimming and light color:  

![Screenshot](Images/Quntis%20LED%20bar.jpg)

I do have this same lamp and wished I could integrate this into my HomeAssistant. So based on the Original Implementation of [Lexy1972](https://github.com/Lexy1972/Reverse-Engineer-a-Quntis-Monitor-LED-Bar-Controller) I migrated the code to be able to run it on an ESP32.

The Implementation was a fun ride as nothing worked in the beginning and I thought my NRF24L01 modules are broken or that the protocol on my model is entirely different and I had to go the same length as they did figuring out the protocol. Then I saw the sentence in the [original README](#controller-using-rfnano-nrf24l01), this part is crucial:

> Here are the address and the fixed part of the data defined. I don't know if this is universal for all devices (probably not).

So I tried multiple ways of figuring out the address of my own remote. After a lot of tries to find out my remote address, and having lots of wrong results and noise I found a very "simple" way to get the address of your own remote - For this you don't need extra hardware, your ESP32 with the NRF24L01 is enough.

Please definitely read the original [README.md](https://github.com/Lexy1972/Reverse-Engineer-a-Quntis-Monitor-LED-Bar-Controller/tree/main/README.md) to understand this project and the amount of work [Lexy1972](https://github.com/Lexy1972/Reverse-Engineer-a-Quntis-Monitor-LED-Bar-Controller) put in it.

## Step 1: Spy on your own remote

To capture it, wire up your NRF24L01 module using the following pins if you use a [ESP32-C3 Super Mini](https://www.amazon.de/dp/B0DMN6VKNN):

```
CE=GPIO1
CS=GPIO5
CLK=GPIO2
MOSI=GPIO4
MISO=GPIO3
```

To capture the address, open the [Quntis Sniffer](https://github.com/bluemaex/Quntis-LED-Controller/tree/main/arduino/Quntis%20Sniffer) Project in the PlatformIO IDE. 
Compile and flash it to the ESP32. This is a very barebone image that does not start any Wifi to avoid as many noise in the 2.4 Ghz Band while sniffing.

Open the Serial monitor at **115200 baud** - the PlatformIO IDE built-in one works fine, or if you prefer a browser go to [terminal.spacehuhn.com](https://terminal.spacehuhn.com/). 

Hold your remote as close to the NRF24L01 as possible and smash the remote button repeatedly. The Quntis remote sends 6 identical packets in a burst per button press and when we detects these duplicate packets we print the decoded packet to the console:

```
Duplicate packet detected (10ms apart)!
────────────────────────────────────
  Raw:     49 80 4A CB A5 BC 8B 3F 81 FC 88 CF E5
  Address: 0x20 0x21 0x01 0x31 0xAA
  Data:    0x00 0x76 0x9A 0x31 0x4A 0x20
```

The `Address:` line is what you want. Copy those five hex values — that's your remote address.

If nothing shows up after a lot of button pressing, try holding the remote closer (practically touching the antenna), or restart the sniffer with `r` in the serial monitor and try again. The RF signal is weak and proximity matters. 


## Step 2: Choose your version

### MQTT Version

In the beginning it was easier to add MQTT And Wifi to the original project and leave everything as is. So use this version if you do not use HomeAssistant or wish to primarely control it through MQTT.

Open the [MQTT Project](https://github.com/bluemaex/Quntis-LED-Controller/tree/main/arduino/Quntis%20ESP32_MQTT) in the PlatformIO IDE and open the file `arduino/Quntis ESP32_MQTT/src/QuntisControl.h`

You need to update your device address
```cpp
byte _address[ADDRESS_LENGTH] = {0x20, 0x21, 0x01, 0x31, 0xAA};
```

and then flash the code to the same ESP32.
The WebUI itself you have to flash separately on the SPIFFS Filesystem with `pio run -e esp32dev -t uploadfs` or using the IDE.

![Screenshot](Images/ESP32_MQTT_webui.png)

If you use HomeAssistant it is picked up automatically as a light.

## ESPHome Setup

Since I control most of my devices via ESPHome I was intrigued to see if it is possible to migrate this to ESPHome. Since there is no official support of NRF24L01 in ESPHome, the only way to get it to work is via the Arduino Subsystem plugin.

To use this version copy [`example-esphome-config.yaml`](example-esphome-config.yaml) as a starting point for your ESPHome device. The only thing you *must* change is the `device_address` field — replace the placeholder with the address you just captured before.

```yaml
device_address: [0x20, 0x21, 0x01, 0x31, 0xAA]
```

The PIN configuration is the same as for the flasher so you don't have to change it if you use the same chip.

Now it is time to compile the ESPHome Version. Be aware it takes quite a bit longer than a normal ESPHome compilation. After flashing Home Assistant should discover the new Device. Adopt it and go to the new Device Details. The ESP has no way to know the light's current state on first boot, so toggle the Power on and off, as in the beginning it might have a wrong state. 

Make sure it is on then press the **Calibrate** switch. This calibration walks it through a full cycle of color and brightness to sync up. You only need to do this once — or any time the state gets confused after a power cut or if you use the original remote.

![Screenshot](Images/ESP32_ESPHome_HomeAssistant.png)


## LI-HY-0214 (ScreenLinear Glow): native ESP-IDF component

The LI-HY-0214 (grey `-GY` and white `-WT`) uses a different radio protocol than the PRO+, so the code above does not work with it. The [`quntis_0214`](components/quntis_0214) component supports it:

- It uses ESPHome's own `spi:` bus and the ESP-IDF framework. Arduino is not necessary.
- It controls the front light (on/off, brightness, color temperature 3000-6500 K) and the backlight (separate switch).
- It also listens to the original remote. Each packet carries the full lamp state, so Home Assistant follows the remote and no calibration is necessary.
- It can find your remote's address and id itself. The sniffer is not necessary.

### Setup

1. Wire the nRF24L01 as for the sniffer. A 10 µF capacitor between VCC and GND near the module helps.
2. Copy [`example-esphome-config-0214.yaml`](example-esphome-config-0214.yaml). Remove the `address` and `remote_id` lines and flash it.
3. Open the logs and press a button on the remote. The component logs a line like this:
   ```
   [quntis_0214] Remote heard. Add to your YAML: address: [0x12, 0x34, 0x56, 0x78, 0x9A], remote_id: [0xAA, 0xBB, 0xCC, 0xDD]
   ```
4. Put the two values in the YAML and flash again. The light and the backlight switch now work from Home Assistant.

### Protocol

Decoded from a LI-HY-0214-GY. It has the same framing as the LI-HY-0213-GY in [gharl77/Quntis-LED-Controller](https://github.com/gharl77/Quntis-LED-Controller).

- Radio: Panchip XN297 on the remote. An nRF24L01+ works with: 1 Mbps, nRF24 CRC off, auto-ack off, 3-byte address `55 0F 71` (the XN297 sync `71 0F 55`, LSB first). The remote sends on channels 19, 53 and 80 (2419/2453/2480 MHz, seen on a -WT in #2). The component uses 80, tested on a -GY.
- Packet (19 bytes after the sync): `[address x5] [11 scrambled data bytes] [CRC x2] [AF]`.
- Scrambling: each data byte is XORed with `BC E5 66 0D AE 8C 88 12 69 EE 1F`, then its bits are reversed.
- CRC-16 over the first 16 bytes: polynomial `0x1021`, init `0xB5D2`, final XOR `0xF494`.
- Data bytes after descrambling:

| Byte | Meaning |
|---|---|
| 0-3 | Remote id |
| 4 | Command, always `30` |
| 5 | Brightness: `00` = front light off, `03`-`FF` = on |
| 6 | Color temperature: `00` = 3000 K, `47` = 4000 K, `A2` = 5000 K, `FF` = 6500 K |
| 7 | Backlight: `00` = off, `E9` = on |
| 8 | Mode, `01` |
| 9 | Counter, +1 for each button press |
| 10 | Sum of bytes 0-9 (mod 256) |

The remote sends each packet about 12 times. The component sends 20 times and continues from the counter of the last remote press it heard.

Have fun and enjoy your new smart light 💡🎉

