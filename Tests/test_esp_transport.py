"""Host-only binary/RPC integrity and actual Espressif SLIP parser regression."""
from pathlib import Path
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Tools'))
from esp_via_stm32 import STM32Transport


class TransportTests(unittest.TestCase):
    def fixture(self):
        bridge = STM32Transport.__new__(STM32Transport)
        bridge.baudrate = 115200
        bridge.port = bridge.name = 'stm32:test'
        bridge.timeout = 1
        bridge.rx = bytearray()
        bridge.sent = bridge.received = bridge.requests = 0
        return bridge

    def test_all_bytes_and_chunk_boundaries(self):
        bridge = self.fixture()
        source = bytes(range(256)) * 17
        wire = bytearray()
        def rpc(command):
            self.assertLessEqual(len(command), 199)
            self.assertTrue(command.startswith('ESP TX '))
            wire.extend(bytes.fromhex(command[7:]))
            return 'OK ESP DONE'
        bridge.rpc = rpc
        self.assertEqual(bridge.write(source), len(source))
        self.assertEqual(wire, source)
        def receive(command):
            self.assertEqual(command, 'ESP RX')
            chunk = wire[:96]
            del wire[:96]
            return 'OK ESP RX ' + chunk.hex()
        bridge.rpc = receive
        received = b''.join(bridge.read(n) for n in [1, 127, 1024, len(source) - 1152])
        self.assertEqual(received, source)

    def test_uncertain_write_is_never_retried(self):
        bridge = self.fixture()
        calls = []
        def fail(command):
            calls.append(command)
            raise TimeoutError('ack lost')
        bridge.rpc = fail
        with self.assertRaises(TimeoutError):
            bridge.write(b'\xc0\xdb\x00' * 40)
        self.assertEqual(len(calls), 1)

    def test_actual_esptool_sync_parser(self):
        from esptool.targets.esp32c3 import ESP32C3ROM
        bridge = self.fixture()
        wire = bytearray()
        rx = bytearray()
        def rpc(command):
            if command.startswith('ESP TX '):
                wire.extend(bytes.fromhex(command[7:]))
                if wire[-1] == 0xc0:
                    packet = bytes(wire[1:-1]).replace(b'\xdb\xdc', b'\xc0').replace(b'\xdb\xdd', b'\xdb')
                    self.assertEqual(packet[:2], b'\x00\x08')
                    payload = struct.pack('<BBHI', 1, 8, 4, 0x55201207) + bytes(4)
                    slip = b'\xc0' + payload.replace(b'\xdb', b'\xdb\xdd').replace(b'\xc0', b'\xdb\xdc') + b'\xc0'
                    rx.extend(slip * 8)
                    wire.clear()
                return 'OK ESP DONE'
            self.assertEqual(command, 'ESP RX')
            chunk = rx[:96]
            del rx[:96]
            return 'OK ESP RX ' + chunk.hex()
        bridge.rpc = rpc
        ESP32C3ROM(bridge, baud=115200).sync()
        self.assertEqual(bridge.received, 14 * 8)


if __name__ == '__main__':
    unittest.main()
