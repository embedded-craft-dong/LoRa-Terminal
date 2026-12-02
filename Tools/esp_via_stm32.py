"""ESP32-C3 ROM transport through STM32 USB CDC, without an external USB-UART.

Requires esptool 4.11.0 and pyserial. Each acknowledged RPC contains <=96 bytes;
no raw serial binary can become a main-board command. No automatic write retry.
"""
from pathlib import Path
import argparse
import hashlib
import json
import os
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
DEPS = ROOT / 'Diagnostics/ESPBridge_20261102/deps'
if DEPS.exists():
    sys.path.insert(0, str(DEPS))
import serial
from serial.tools import list_ports


class STM32Transport:
    def __init__(self, port):
        found = [p for p in list_ports.comports() if p.device == port]
        expected = os.environ.get('LORA_BOARD_SERIAL')
        if (len(found) != 1 or (found[0].vid, found[0].pid) != (0x0483, 0x5740) or
                (expected and found[0].serial_number != expected)):
            raise RuntimeError('Main-board USB identity mismatch')
        self.serial = serial.Serial(port=None, baudrate=115200, timeout=.05, write_timeout=2)
        self.serial.dtr = self.serial.rts = False
        self.serial.port = port
        self.serial.open()
        self.port = self.name = 'stm32:' + port
        self.baudrate = 115200
        self.timeout = 3
        self.write_timeout = 3
        self.rx = bytearray()
        self.sent = self.received = self.requests = 0
        # Finish an abandoned line/remote stream before issuing any ESP command.
        self.serial.write(b'\nR OFF\n')
        time.sleep(.3)
        self.serial.reset_input_buffer()
        if not self.rpc('PING').startswith('OK'):
            raise RuntimeError('Main-board console is not ready')

    def rpc(self, command):
        encoded = command.encode('ascii')
        if len(encoded) > 220 or b'\n' in encoded:
            raise ValueError('Invalid RPC')
        self.serial.write(encoded + b'\n')
        self.requests += 1
        reply = bytearray()
        deadline = time.monotonic() + 5
        while time.monotonic() < deadline:
            byte = self.serial.read(1)
            if byte == b'\n':
                value = reply.decode('ascii').rstrip('\r')
                if not value.startswith('OK'):
                    raise RuntimeError(value)
                return value
            reply.extend(byte)
            if len(reply) > 255:
                raise RuntimeError('Oversized console response')
        raise TimeoutError('STM32 RPC timed out; command is NOT retried')

    def poll(self):
        response = self.rpc('ESP RX')
        if not response.startswith('OK ESP RX '):
            raise RuntimeError(response)
        data = bytes.fromhex(response[10:])
        self.rx.extend(data)
        self.received += len(data)

    def write(self, data):
        if self.baudrate != 115200:
            raise ValueError('This bridge supports 115200 baud only')
        for start in range(0, len(data), 96):
            part = data[start:start + 96]
            self.rpc('ESP TX ' + part.hex())
            self.sent += len(part)
        return len(data)

    def read(self, size=1):
        if size <= 0:
            return b''
        deadline = time.monotonic() + (self.timeout or 0)
        while len(self.rx) < size:
            self.poll()
            if len(self.rx) >= size or time.monotonic() >= deadline:
                break
            time.sleep(.002)
        result = bytes(self.rx[:size])
        del self.rx[:size]
        return result

    def inWaiting(self):
        if not self.rx:
            self.poll()
        return len(self.rx)

    @property
    def in_waiting(self):
        return self.inWaiting()

    def flushInput(self):
        for _ in range(64):
            self.rx.clear()
            self.poll()
            if not self.rx:
                return
        raise RuntimeError('ESP UART does not become idle')

    reset_input_buffer = flushInput

    def flushOutput(self):
        pass  # Every write waits for STM32 acceptance into its persistent DMA buffer.

    def close(self):
        pass  # esptool may close on failed sync; the owner must still send ESP END.


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=['probe', 'flash', 'at'])
    parser.add_argument('--port', default='COM18')
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    result = {'action': args.action, 'transport': 'STM32 USB CDC -> USART1 -> ESP UART0', 'flash_written': False}
    bridge = STM32Transport(args.port)
    try:
        result['board'] = bridge.rpc('UPDATE STATUS')
        bridge.rpc('POWER ACTIVE')
        bridge.rpc('STOP_AUDIO')
        if args.action == 'at':
            bridge.rpc('ESP RUN')
            time.sleep(2)
            bridge.flushInput()
            responses = {}
            for command in ['AT', 'AT+GMR']:
                bridge.write((command + '\r\n').encode())
                bridge.timeout = 2
                responses[command] = bridge.read(1024).decode('utf-8', errors='replace')
            result['responses'] = responses
            result['verified'] = all('\r\nOK\r\n' in x for x in responses.values())
            print(json.dumps(responses, ensure_ascii=False), flush=True)
        else:
            import esptool
            from esptool.targets.esp32c3 import ESP32C3ROM
            bridge.rpc('ESP ROM')
            bridge.timeout = .3
            boot = bridge.read(1024)
            (args.output / 'rom_boot.bin').write_bytes(boot)
            result['boot_log'] = boot.decode('utf-8', errors='replace')
            print('ROM boot:', repr(boot), flush=True)
            esp = ESP32C3ROM(bridge, baud=115200)
            esp.connect(mode='no_reset', attempts=1)
            esp.flash_spi_attach(0)
            chip = esp.get_chip_description()
            flash_id = esp.flash_id()
            result.update(chip=chip, flash_id=hex(flash_id), security=esp.get_security_info())
            print('Connected:', chip, 'flash:', hex(flash_id), flush=True)
            if (flash_id >> 16) & 255 != 0x16:
                raise RuntimeError('Expected a 4 MiB ESP32-C3 flash')
            if args.action == 'flash':
                image = ROOT / 'ESP32/ESP32C3_RevD_AT_4.1.1.bin'
                digest = hashlib.sha256(image.read_bytes()).hexdigest()
                if digest != 'b0b1568f6df86f94b678d1ac839ea9cf7ff38a4bb518192c03207e5d1740e52c':
                    raise RuntimeError('AT image SHA256 differs from reviewed manifest')
                # Espressif handles security checks, compressed ROM writing and MD5 verification.
                esptool.main(['--chip', 'esp32c3', '--before', 'no_reset', '--after', 'no_reset',
                              '--no-stub', 'write_flash', '-z', '0x0', str(image)], esp=esp)
                result.update(flash_written=True, image_sha256=digest)
                actual_md5 = esp.flash_md5sum(0, image.stat().st_size)
                expected_md5 = hashlib.md5(image.read_bytes()).hexdigest()
                if actual_md5.lower() != expected_md5:
                    raise RuntimeError('Full-image MD5 readback mismatch')
                result['verified_md5'] = actual_md5
            result['verified'] = True
    except Exception as exc:
        result['error'] = f'{type(exc).__name__}: {exc}'
        raise
    finally:
        result.update(tx_bytes=bridge.sent, rx_bytes=bridge.received, requests=bridge.requests)
        try:
            result['cleanup'] = bridge.rpc('ESP END')
        except Exception as exc:
            result['cleanup_error'] = str(exc)
        bridge.serial.close()
        (args.output / 'result.json').write_text(json.dumps(result, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')


if __name__ == '__main__':
    main()
