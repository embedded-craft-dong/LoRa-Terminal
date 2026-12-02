"""Bundled console Python runner for existing local build scripts.

This is intentionally separate from the windowed GUI. Nested sys.executable
calls run scripts again instead of spawning another GUI or requiring Python.
"""
import argparse
import collections
import ctypes
import datetime
import hashlib
import html
import json
import logging
import os
import pathlib
import re
import runpy
import secrets
import shutil
import struct
import subprocess
import sys
import tempfile
import traceback
import unittest
import uuid
import xml.etree.ElementTree


def main():
    if len(sys.argv) < 2 or not sys.argv[1].lower().endswith('.py'):
        raise ValueError('Expected a local project Python script')
    path = pathlib.Path(sys.argv[1]).resolve(strict=True)
    sys.argv = sys.argv[1:]
    sys.path.insert(0, str(path.parent))
    for stream in (sys.stdout, sys.stderr):
        if stream:
            stream.reconfigure(encoding='utf-8', errors='replace', line_buffering=True)
    # Build programs and test executables are console tools; keep them hidden.
    original = subprocess.Popen
    class HiddenProcess(original):
        def __init__(self, *args, **kwargs):
            if os.name == 'nt':
                kwargs['creationflags'] = kwargs.get('creationflags', 0) | 0x08000000
            super().__init__(*args, **kwargs)
    subprocess.Popen = HiddenProcess
    runpy.run_path(str(path), run_name='__main__')


if __name__ == '__main__':
    try:
        main()
    except Exception:
        traceback.print_exc()
        sys.exit(1)
