"""LoRa SD Upgrade Studio — Chinese, portable Qt desktop front end."""
from pathlib import Path
import datetime
import json
import os
import sys
import threading
import traceback

from PySide6.QtCore import Qt, QThread, Signal, QUrl, QSize, QTimer
from PySide6.QtGui import QColor, QFont, QIcon, QPainter, QPixmap, QDesktopServices, QIntValidator
from PySide6.QtSvg import QSvgRenderer
from PySide6.QtWidgets import (QApplication, QMainWindow, QWidget, QFrame, QLabel,
    QVBoxLayout, QHBoxLayout, QGridLayout, QPushButton, QLineEdit, QComboBox,
    QStackedWidget, QFileDialog, QPlainTextEdit, QProgressBar, QScrollArea,
    QSizePolicy, QMessageBox)
import studio_core as core

APP_DIR = Path(sys.executable).parent if getattr(sys, 'frozen', False) else Path(__file__).parent
SETTINGS = APP_DIR / 'UpgradeTools/studio_settings.json'
HISTORY = APP_DIR / 'UpgradeTools/studio_history.json'

STYLE = '''
QWidget { background: #0e1622; color: #e9eef4; font-family: "Microsoft YaHei UI", "Segoe UI"; font-size: 13px; }
QMainWindow { background: #0e1622; }
QFrame#sidebar { background: #0a111b; border-right: 1px solid #233143; }
QFrame#card { background: #151f2e; border: 1px solid #2a384a; border-radius: 16px; }
QFrame#card QLabel { background: transparent; }
QFrame#sidebar QLabel { background: transparent; }
QLabel#muted { color: #98a9bd; }
QLabel#eyebrow { color: #79cbb7; font-size: 11px; font-weight: 600; }
QLabel#heading { color: #f2f5f9; font-size: 28px; font-weight: 600; }
QLabel#section { font-size: 17px; font-weight: 600; }
QLabel#number { font-family: "Segoe UI"; font-size: 30px; font-weight: 600; }
QLabel#pill { background: #163730; color: #8ce0c7; border: 1px solid #285248; border-radius: 12px; padding: 6px 12px; }
QPushButton { background: #213147; border: 1px solid #35465d; border-radius: 9px; padding: 10px 16px; font-weight: 500; }
QPushButton:hover { background: #2b405a; border-color: #60758e; }
QPushButton:pressed { background: #172536; }
QPushButton:focus { border: 1px solid #8adac4; }
QPushButton:disabled { color: #617185; background: #192434; border-color: #293547; }
QPushButton#primary { background: #86ddc2; color: #0b2924; border: 1px solid #86ddc2; font-weight: 600; }
QPushButton#primary:hover { background: #a0ead4; }
QPushButton#primary:disabled { color: #6c9086; background: #254039; border-color: #254039; }
QPushButton#nav { text-align: left; background: transparent; border: 0; color: #a5b3c5; padding: 13px 15px; }
QPushButton#nav:checked { background: #20352f; color: #9de5ce; }
QPushButton#nav:hover { background: #182536; }
QPushButton#link { background: transparent; border: 0; color: #95c7e9; padding: 5px; }
QLineEdit, QComboBox { background: #0e1724; border: 1px solid #35465b; border-radius: 9px; padding: 10px 12px; min-height: 20px; selection-background-color: #337c6b; }
QLineEdit:focus, QComboBox:focus { border-color: #82d8bf; }
QLineEdit:disabled, QComboBox:disabled { color: #69798e; }
QComboBox::drop-down { border: 0; width: 26px; }
QComboBox QAbstractItemView { background: #192739; color: #edf3f8; selection-background-color: #294c43; }
QPlainTextEdit { background: #0b131f; border: 1px solid #29394b; border-radius: 10px; padding: 10px; selection-background-color: #345f73; font-family: "Consolas", "Microsoft YaHei UI"; font-size: 12px; }
QProgressBar { background: #253244; border: 0; border-radius: 3px; height: 6px; max-height: 6px; }
QProgressBar::chunk { background: #84d9c1; border-radius: 3px; }
QScrollArea { border: 0; }
QScrollBar:vertical { background: transparent; width: 8px; margin: 0; }
QScrollBar::handle:vertical { background: #3a4b60; border-radius: 4px; min-height: 28px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QToolTip { background: #25354a; color: #fff; border: 1px solid #425670; padding: 6px; }
'''

PATHS = {
 'chip': '<rect x="6" y="6" width="12" height="12" rx="3"/><path d="M9 2v4m6-4v4M9 18v4m6-4v4M2 9h4m-4 6h4m12-6h4m-4 6h4"/><rect x="10" y="10" width="4" height="4" rx="1"/>',
 'box': '<path d="M12 3l9 5v9l-9 5-9-5V8zM3 8l9 5 9-5M12 13v9M7 5.8l9 5"/>',
 'check': '<path d="M12 2l9 4v6c0 5-5 8-9 10-4-2-9-5-9-10V6zM7 12l3 3 7-7"/>',
 'history': '<path d="M3 10a9 9 0 1 1 2 8M3 3v7h7m2-4v6l4 2"/>',
 'settings': '<path d="M4 6h16M4 12h16M4 18h16"/><circle cx="8" cy="6" r="2"/><circle cx="16" cy="12" r="2"/><circle cx="10" cy="18" r="2"/>',
 'folder': '<path d="M3 7V5h7l2 3h9v12H3z"/>',
 'sd': '<path d="M7 2h11a2 2 0 0 1 2 2v16H4V5zM9 3v5m4-5v5m4-5v5"/>',
 'arrow': '<path d="M4 12h16m-6-6l6 6-6 6"/>',
 'help': '<circle cx="12" cy="12" r="9"/><path d="M9 9a3 3 0 1 1 4 3c-1 1-1 1-1 3m0 2v.1"/>'}


def icon(name, color='#a7c3d3', size=22):
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24"><g fill="none" stroke="{color}" stroke-width="1.6" stroke-linecap="round" stroke-linejoin="round">{PATHS[name]}</g></svg>'
    pix = QPixmap(size * 2, size * 2)
    pix.fill(Qt.transparent)
    painter = QPainter(pix)
    QSvgRenderer(svg.encode()).render(painter)
    painter.end()
    pix.setDevicePixelRatio(2)
    return QIcon(pix)


def label(text, kind=None, wrap=False):
    w = QLabel(text)
    w.setTextFormat(Qt.PlainText)
    if kind:
        w.setObjectName(kind)
    w.setWordWrap(wrap)
    if wrap:
        w.setSizePolicy(QSizePolicy.Preferred, QSizePolicy.Minimum)
    return w


def button(text, callback, kind='', glyph=None):
    w = QPushButton(text)
    w.setCursor(Qt.PointingHandCursor)
    w.setMinimumHeight(40)
    if kind:
        w.setObjectName(kind)
    if glyph:
        w.setIcon(icon(glyph, '#0b2924' if kind == 'primary' else '#a7c3d3'))
        w.setIconSize(QSize(20, 20))
    w.clicked.connect(callback)
    return w


def card(title, subtitle=None):
    frame = QFrame()
    frame.setObjectName('card')
    layout = QVBoxLayout(frame)
    layout.setContentsMargins(24, 22, 24, 22)
    layout.setSpacing(14)
    layout.addWidget(label(title, 'section'))
    if subtitle:
        layout.addWidget(label(subtitle, 'muted', True))
    return frame, layout


class Job(QThread):
    progress = Signal(str)
    success = Signal(object)
    failure = Signal(str)

    def __init__(self, action):
        super().__init__()
        self.action = action
        self.cancel = threading.Event()

    def run(self):
        try:
            self.success.emit(self.action(self.progress.emit, self.cancel))
        except Exception as exc:
            self.failure.emit(str(exc))


class Studio(QMainWindow):
    def __init__(self):
        super().__init__()
        self.setWindowTitle('LoRa 升级工作台')
        self.setWindowIcon(icon('chip', '#86ddc2', 64))
        self.resize(1180, 860)
        self.setMinimumSize(920, 680)
        self.setAcceptDrops(True)
        self.job = None
        self.jobs = []
        self.package = None
        self.package_state = None
        self.detected_state = None
        self.busy_kind = None
        self.close_pending = False
        self.log_lines = []
        self.settings = self.read_json(SETTINGS, {})
        self.history = self.read_json(HISTORY, [])
        if not isinstance(self.settings, dict):
            self.settings = {}
        if not isinstance(self.history, list):
            self.history = []
        self.build_ui()
        self.refresh_plan()

    @staticmethod
    def read_json(path, fallback):
        try:
            return json.loads(path.read_text(encoding='utf-8'))
        except (OSError, ValueError):
            return fallback

    def build_ui(self):
        root = QWidget()
        self.setCentralWidget(root)
        shell = QHBoxLayout(root)
        shell.setContentsMargins(0, 0, 0, 0)
        shell.setSpacing(0)
        side = QFrame()
        side.setObjectName('sidebar')
        side.setFixedWidth(190)
        left = QVBoxLayout(side)
        left.setContentsMargins(18, 30, 18, 22)
        left.setSpacing(9)
        logo = QLabel()
        logo.setPixmap(icon('chip', '#86ddc2', 40).pixmap(40, 40))
        left.addWidget(logo)
        left.addSpacing(4)
        left.addWidget(label('LoRa', 'heading'))
        left.addWidget(label('升级工作台', 'muted'))
        left.addSpacing(28)
        self.nav = []
        for i, (text, glyph) in enumerate([('制作升级包', 'box'), ('校验与写入', 'check'), ('操作记录', 'history'), ('设置与帮助', 'settings')]):
            b = button(text, lambda checked=False, n=i: self.select_page(n), 'nav', glyph)
            b.setCheckable(True)
            self.nav.append(b)
            left.addWidget(b)
        left.addStretch()
        left.addWidget(label('本地处理 · 文件留在电脑', 'muted', True))
        left.addWidget(label('DESKTOP  /  ' + core.APP_VERSION, 'eyebrow'))
        shell.addWidget(side)
        workspace = QVBoxLayout()
        workspace.setContentsMargins(30, 24, 30, 20)
        workspace.setSpacing(16)
        top = QHBoxLayout()
        top.addWidget(label('FIRMWARE  /  SD CARD', 'eyebrow'))
        top.addStretch()
        top.addWidget(label('无需连接板子即可制作', 'pill'))
        workspace.addLayout(top)
        self.pages = QStackedWidget()
        workspace.addWidget(self.pages, 1)
        self.make_page()
        self.verify_page()
        self.history_page()
        self.settings_page()
        self.notice = label('选择 HEX 开始，或校验已经制作好的 .ltu 升级包。', 'muted', True)
        workspace.addWidget(self.notice)
        shell.addLayout(workspace, 1)
        self.select_page(0)

    def page(self, title, subtitle):
        content = QWidget()
        layout = QVBoxLayout(content)
        layout.setContentsMargins(0, 0, 6, 0)
        layout.setSpacing(18)
        layout.addWidget(label(title, 'heading'))
        layout.addWidget(label(subtitle, 'muted', True))
        scroll = QScrollArea()
        scroll.setWidgetResizable(True)
        scroll.setWidget(content)
        self.pages.addWidget(scroll)
        return layout

    def file_row(self, hint, browse):
        row = QHBoxLayout()
        edit = QLineEdit()
        edit.setPlaceholderText(hint)
        row.addWidget(edit, 1)
        row.addWidget(button('选择文件', browse, glyph='folder'))
        return row, edit

    def make_page(self):
        layout = self.page('让下一次升级，简单一点。', '选择刚编译的 HEX，核对当前版本。工作台会完成重编译、分区处理与签名校验。')
        frame, body = card('01   选择固件', '拖入 .hex 文件，或从电脑选择。适用于本工程的普通开发版 HEX。')
        row, self.hex_path = self.file_row('选择 MDK-ARM / Lora_terminal / Lora_terminal.hex', self.pick_hex)
        self.hex_path.setAccessibleName('固件 HEX 路径')
        self.hex_path.setObjectName('sourceHex')
        self.hex_path.textChanged.connect(self.invalidate_build)
        body.addLayout(row)
        layout.addWidget(frame)
        frame, body = card('02   板子当前版本', '填写板子“更新”页上显示的当前值；连接 USB 时也可以只读获取。')
        row = QHBoxLayout()
        versions = QVBoxLayout()
        versions.addWidget(label('当前版本号', 'muted'))
        self.version = QLineEdit()
        self.version.setPlaceholderText('例如 36')
        self.version.setAccessibleName('当前版本号')
        self.version.setObjectName('currentVersion')
        self.version.setMaxLength(10)
        self.version.textChanged.connect(self.refresh_plan)
        versions.addWidget(self.version)
        row.addLayout(versions, 2)
        slots = QVBoxLayout()
        slots.addWidget(label('当前分区', 'muted'))
        self.slot = QComboBox()
        self.slot.addItems(['请选择', 'A', 'B'])
        self.slot.setAccessibleName('当前分区')
        self.slot.setObjectName('currentSlot')
        self.slot.currentTextChanged.connect(self.refresh_plan)
        slots.addWidget(self.slot)
        row.addLayout(slots, 1)
        self.detect = button('读取主板', self.detect_board)
        row.addWidget(self.detect, 0, Qt.AlignBottom)
        body.addLayout(row)
        self.target_label = label('待填写  →  自动选择下一个版本与备用分区', 'eyebrow')
        body.addWidget(self.target_label)
        layout.addWidget(frame)
        frame, body = card('03   制作与校验')
        stages = QHBoxLayout()
        for text in ['复核 HEX', '运行检查', '编译备用分区', '签名与校验']:
            stages.addWidget(label(text, 'muted'))
        body.addLayout(stages)
        self.bar = QProgressBar()
        self.bar.setTextVisible(False)
        self.bar.setValue(0)
        body.addWidget(self.bar)
        self.stage_label = label('就绪后生成到电脑；SD 卡可以稍后再接。', 'muted', True)
        body.addWidget(self.stage_label)
        actions = QHBoxLayout()
        self.make_btn = button('制作升级包', self.make_package, 'primary', 'box')
        self.cancel_btn = button('停止制作', self.cancel_build)
        self.cancel_btn.setVisible(False)
        actions.addWidget(self.make_btn)
        actions.addWidget(self.cancel_btn)
        actions.addStretch()
        self.log_toggle = button('展开日志', self.toggle_log, 'link')
        actions.addWidget(self.log_toggle)
        body.addLayout(actions)
        self.logs = QPlainTextEdit()
        self.logs.setReadOnly(True)
        self.logs.setMinimumHeight(150)
        self.logs.setVisible(False)
        body.addWidget(self.logs)
        layout.addWidget(frame)
        layout.addStretch()

    def verify_page(self):
        layout = self.page('每一份升级包，都有据可查。', '检查签名、固件内容与目标分区，通过后再写入 SD 卡。')
        frame, body = card('选择升级包')
        row, self.package_path = self.file_row('选择 update.ltu，也可以直接拖入窗口', self.pick_package)
        self.package_path.textChanged.connect(self.invalidate_package)
        self.package_path.setAccessibleName('升级包路径')
        self.package_path.setObjectName('packagePath')
        body.addLayout(row)
        self.verify_btn = button('校验升级包', self.verify, 'primary', 'check')
        body.addWidget(self.verify_btn, 0, Qt.AlignLeft)
        layout.addWidget(frame)
        frame, body = card('校验结果')
        self.result_title = label('等待校验', 'section')
        self.result_detail = label('文件完整性、数字签名和分区信息将在这里显示。', 'muted', True)
        self.result_detail.setTextInteractionFlags(Qt.TextSelectableByMouse)
        self.result_detail.setMinimumHeight(92)
        body.addWidget(self.result_title)
        body.addWidget(self.result_detail)
        self.open_result = button('打开文件所在位置', self.open_package_folder, 'link', 'folder')
        self.open_result.setEnabled(False)
        body.addWidget(self.open_result, 0, Qt.AlignLeft)
        layout.addWidget(frame)
        frame, body = card('写入 SD 卡', '只写入根目录 update.ltu。已有升级包先备份到电脑，其他文件保持不变。')
        self.compat_label = label('先在“制作升级包”页填写板子的当前版本与分区。', 'muted', True)
        body.addWidget(self.compat_label)
        row = QHBoxLayout()
        self.drive = QComboBox()
        self.drive.addItem('点击刷新，查找 FAT32 SD 卡', None)
        self.drive.setMinimumWidth(200)
        self.drive.setAccessibleName('SD 卡目标')
        self.drive.setObjectName('sdVolume')
        self.drive.currentIndexChanged.connect(self.refresh_copy)
        row.addWidget(self.drive, 1)
        self.scan = button('刷新', self.scan_drives)
        row.addWidget(self.scan)
        body.addLayout(row)
        self.copy_btn = button('写入并读回校验', self.copy_to_sd, 'primary', 'sd')
        self.copy_btn.setEnabled(False)
        body.addWidget(self.copy_btn, 0, Qt.AlignLeft)
        self.copy_hint = label('写入完成后，在 Windows 安全弹出，再到板子“更新”页检查并安装。', 'muted', True)
        body.addWidget(self.copy_hint)
        layout.addWidget(frame)
        layout.addStretch()

    def history_page(self):
        layout = self.page('每一步，都留有记录。', '制作、校验与写入结果保存在本机，可随时回看文件与校验摘要。')
        self.history_text = QPlainTextEdit()
        self.history_text.setReadOnly(True)
        self.history_text.setMinimumHeight(400)
        layout.addWidget(self.history_text, 1)
        self.render_history()

    def settings_page(self):
        layout = self.page('准备好环境，其余交给工作台。', '程序内置运行环境。制作 HEX 升级包仍使用这台电脑的工程与编译工具。')
        frame, body = card('工程位置')
        row = QHBoxLayout()
        self.project = QLineEdit(self.settings.get('project', core.DEFAULT_PROJECT))
        self.project.setAccessibleName('工程目录')
        self.project.setObjectName('projectPath')
        row.addWidget(self.project, 1)
        row.addWidget(button('选择目录', self.pick_project, glyph='folder'))
        body.addLayout(row)
        self.env_btn = button('检查制作环境', self.check_environment)
        body.addWidget(self.env_btn, 0, Qt.AlignLeft)
        self.env_label = label('需要完整工程、Keil ARMCC、GCC 和原有签名密钥。\n校验已有 .ltu 无需安装 Python 或编译工具。', 'muted', True)
        body.addWidget(self.env_label)
        layout.addWidget(frame)
        frame, body = card('三步完成一次更新')
        for text in ['1  在 Keil 保存并重新编译主程序，选择本次生成的开发版 HEX。',
                     '2  填写板子当前版本与分区，制作成功后选择 SD 卡写入。',
                     '3  安全弹出 SD 卡，板子接管后检查升级包、安装并重新启动。']:
            body.addWidget(label(text, 'muted', True))
        body.addWidget(label('普通 HEX 需要按备用分区重新链接，不能直接改扩展名。工作台会验证它与当前源码一致，自动生成下一版本。', 'muted', True))
        layout.addWidget(frame)
        frame, body = card('排障记录与使用说明')
        body.addWidget(label('持续记录“踩了什么坑、如何发现、如何解决、验证到哪一步”。历史失败与待验收项均保留。', 'muted', True))
        row = QHBoxLayout()
        row.addWidget(button('打开排障案例册', self.open_journal, glyph='history'))
        row.addWidget(button('打开使用说明', self.open_help, glyph='help'))
        body.addLayout(row)
        layout.addWidget(frame)
        layout.addStretch()

    def select_page(self, number):
        self.pages.setCurrentIndex(number)
        for i, b in enumerate(self.nav):
            b.setChecked(i == number)

    def notify(self, text, error=False):
        preview = '\n'.join(text.splitlines()[:3])
        if len(preview) > 280 or preview != text:
            preview = preview[:280] + '…\n完整信息可在日志或操作记录中查看。'
        self.notice.setText(preview)
        self.notice.setStyleSheet('color: ' + ('#ffbdad' if error else '#a0d7c7') + ';')

    def refresh_plan(self):
        if not hasattr(self, 'target_label'):
            return
        try:
            ver, target = core.plan(self.version.text(), self.slot.currentText())
            self.target_label.setText(f'当前 v{ver - 1} / {self.slot.currentText()}    →    新版本 v{ver} / {target}')
        except ValueError:
            self.target_label.setText('待填写  →  自动选择下一个版本与备用分区')
        if hasattr(self, 'copy_btn'):
            self.refresh_copy()
        if self.detected_state and (self.version.text(), self.slot.currentText()) != (str(self.detected_state['version']), self.detected_state['slot']):
            self.detected_state = None

    def invalidate_build(self):
        if not self.job:
            self.bar.setRange(0, 100)
            self.bar.setValue(0)
            self.stage_label.setText('就绪后生成到电脑；SD 卡可以稍后再接。')

    def invalidate_package(self):
        self.package = None
        if hasattr(self, 'result_title'):
            self.result_title.setText('等待校验')
            self.result_detail.setText('文件完整性、数字签名和分区信息将在这里显示。')
            self.open_result.setEnabled(False)
            self.refresh_copy()

    def refresh_copy(self):
        compatible = False
        try:
            core.plan(self.version.text(), self.slot.currentText())
            if self.package:
                core.compatible(self.package, self.version.text(), self.slot.currentText())
                compatible = True
                self.compat_label.setText(f'当前 v{self.version.text()} / {self.slot.currentText()}  →  升级至 v{self.package["version"]} / {self.package["slot"]}')
            else:
                self.compat_label.setText('先校验升级包，再核对目标 SD 卡。')
        except ValueError as exc:
            self.compat_label.setText(str(exc))
        self.copy_btn.setEnabled(compatible and self.drive.currentData() is not None and self.job is None)

    def pick_hex(self):
        if self.job:
            return
        path, _ = QFileDialog.getOpenFileName(self, '选择开发版 HEX', str(Path(self.project.text()) / 'MDK-ARM/Lora_terminal'), '固件 (*.hex)')
        if path:
            self.hex_path.setText(path)

    def pick_package(self):
        if self.job:
            return
        path, _ = QFileDialog.getOpenFileName(self, '选择升级包', str(Path(self.project.text()) / 'Build/SdUpgrades'), '升级包 (*.ltu)')
        if path:
            self.package_path.setText(path)

    def pick_project(self):
        if self.job:
            return
        path = QFileDialog.getExistingDirectory(self, '选择完整工程目录', self.project.text())
        if path:
            self.project.setText(path)

    def save_settings(self):
        try:
            core.save_json(SETTINGS, {'project': self.project.text()})
        except OSError as exc:
            self.log('设置无法保存：' + str(exc))

    def run_job(self, action, success, kind):
        if self.job:
            return
        self.save_settings()
        self.busy_kind = kind
        self.job = job = Job(action)
        self.jobs.append(job)
        job.progress.connect(self.log)
        job.success.connect(success)
        job.failure.connect(self.failed)
        job.finished.connect(lambda: self.finished_job(job))
        for w in [self.make_btn, self.verify_btn, self.detect, self.scan, self.copy_btn,
                  self.hex_path, self.version, self.slot, self.package_path, self.project, self.env_btn]:
            w.setEnabled(False)
        self.cancel_btn.setVisible(kind == 'build')
        self.cancel_btn.setEnabled(True)
        self.notify({'build': '正在制作，完成后会显示校验结果。', 'verify': '正在校验文件…',
                     'copy': '正在写入并读回校验，请保持 SD 卡连接。', 'scan': '正在查找 SD 卡…',
                     'detect': '正在只读获取主板版本…', 'env': '正在检查本机环境…'}[kind])
        job.start()

    def finished_job(self, job):
        self.jobs.remove(job)
        self.job = None
        self.busy_kind = None
        for w in [self.make_btn, self.verify_btn, self.detect, self.scan, self.hex_path,
                  self.version, self.slot, self.package_path, self.project, self.env_btn]:
            w.setEnabled(True)
        self.cancel_btn.setVisible(False)
        if self.bar.maximum() == 0:
            self.bar.setRange(0, 100)
            self.bar.setValue(0)
        self.refresh_copy()
        job.deleteLater()
        if self.close_pending:
            self.close()

    def failed(self, message):
        self.notify(message, True)
        self.log('未完成：' + message)
        if self.busy_kind == 'build':
            self.stage_label.setText('制作未完成 · 日志已保留，未写入 SD 卡')
            self.logs.setVisible(True)
            self.log_toggle.setText('收起日志')
        elif self.busy_kind == 'verify':
            self.result_title.setText('校验未通过')
            self.result_detail.setText(message)
        elif self.busy_kind == 'env':
            self.env_label.setText(message)
        self.record('未完成', {'action': self.busy_kind, 'reason': message})

    def log(self, message):
        self.logs.appendPlainText(message)
        stages = {'[1/4]': '1 / 4   复核 HEX：独立重编译并逐字节比对', '[2/4]': '2 / 4   检查引导、签名与 UI 回归',
                  '[3/4]': '3 / 4   编译备用分区与新版本', '[4/4]': '4 / 4   签名并验证最终升级包'}
        for marker, text in stages.items():
            if marker in message:
                self.stage_label.setText(text)

    def toggle_log(self):
        self.logs.setVisible(not self.logs.isVisible())
        self.log_toggle.setText('收起日志' if self.logs.isVisible() else '展开日志')

    def make_package(self):
        try:
            core.plan(self.version.text(), self.slot.currentText())
            if not self.hex_path.text().strip():
                raise ValueError('请先选择刚编译的 HEX 文件。')
        except ValueError as exc:
            self.notify(str(exc), True)
            return
        self.logs.clear()
        self.bar.setRange(0, 0)
        self.stage_label.setText('正在检查制作环境…')
        project, source = self.project.text(), self.hex_path.text().strip()
        version, slot = int(self.version.text()), self.slot.currentText()
        self.run_job(lambda report, cancel: core.build_package(project, source, version, slot, report, cancel), self.made, 'build')

    def made(self, result):
        self.bar.setRange(0, 100)
        self.bar.setValue(100)
        self.stage_label.setText('制作完成 · 固件签名与内容校验通过')
        self.package_path.setText(result['path'])
        self.verified(result)
        self.record('制作成功', result)
        self.select_page(1)
        self.notify('升级包已保存到电脑。接入 SD 卡后，点击刷新并选择目标盘即可写入。')

    def cancel_build(self):
        if self.job and self.busy_kind == 'build':
            self.job.cancel.set()
            self.cancel_btn.setEnabled(False)
            self.stage_label.setText('正在停止本次编译，请稍候…')

    def verify(self):
        path = self.package_path.text().strip()
        if not path:
            self.notify('请先选择 .ltu 升级包。', True)
            return
        self.invalidate_package()
        self.run_job(lambda report, cancel: core.inspect_package(path), self.verified, 'verify')

    def verified(self, info):
        self.package = info
        self.result_title.setText(f'校验通过    ·    v{info["version"]} / {info["slot"]}')
        self.result_detail.setText(f'数字签名与固件内容均有效    ·    {info["image_bytes"] / 1024:.1f} KB\n'
                                   f'SHA-256  {info["sha256"]}\n{info["path"]}')
        self.open_result.setEnabled(True)
        self.refresh_copy()
        self.record('校验通过', info)
        self.notify('文件校验通过。写入前还会核对当前版本、目标分区与 SD 介质身份。')

    def scan_drives(self):
        self.run_job(lambda report, cancel: core.volumes(), self.scanned, 'scan')

    def scanned(self, drives):
        self.drive.clear()
        self.drive.addItem('请选择目标 SD 卡', None)
        for v in drives:
            if v['fs'] == 'FAT32' and not v['system'] and v['bus'] in ('USB', 'SD', 'MMC'):
                identity = {key: v[key] for key in ('root', 'id', 'disk_id', 'fs', 'bus', 'system')}
                self.drive.addItem(f'{v["root"]}  {v["label"] or "SD 卡"}   ·   可用 {v["free"] / 2**30:.1f} GB', identity)
        self.notify('请选择要写入的 SD 卡。' if self.drive.count() > 1 else '未发现可用 FAT32 SD 卡。可以先制作到电脑，之后再接入读卡器或主板。')

    def copy_to_sd(self):
        if not self.package or not self.drive.currentData():
            return
        info, identity = dict(self.package), self.drive.currentData()
        dest = identity['root']
        ver, slot = self.version.text(), self.slot.currentText()
        archive = Path(self.project.text()) / 'Build/SdUpgrades/StudioTransfers'
        detected = dict(self.detected_state) if self.detected_state else None
        def perform(report, cancel):
            if detected:
                now = core.read_board()
                if now != detected:
                    raise ValueError('主板状态已变化，请重新读取版本并核对升级包。')
            return core.copy_package(info, dest, ver, slot, archive, expected_identity=identity)
        self.run_job(perform, self.copied, 'copy')

    def copied(self, result):
        self.copy_hint.setText('写入成功，读回校验一致。请在 Windows 安全弹出，再到板子“更新”页检查并安装。')
        self.notify('SD 卡写入完成。此步骤准备了升级文件，尚未在板子上安装。')
        self.record('SD 写入成功', result)

    def detect_board(self):
        self.run_job(lambda report, cancel: core.read_board(), self.detected, 'detect')

    def detected(self, result):
        self.version.setText(str(result['version']))
        self.slot.setCurrentText(result['slot'])
        self.detected_state = result
        self.notify(f'已读取 {result["port"]}：v{result["version"]} / {result["slot"]}，未改变板子状态。')

    def check_environment(self):
        project = self.project.text()
        self.run_job(lambda report, cancel: str(core.project_check(project)),
                     lambda result: (self.env_label.setText('制作环境已就绪。程序已内置 Python，无需另行配置。\n' + result), self.notify('工程与编译工具检查通过。')), 'env')

    def record(self, action, detail):
        self.history.insert(0, {**detail, 'time': datetime.datetime.now().astimezone().isoformat(timespec='seconds'), 'action': action})
        self.history = self.history[:100]
        try:
            core.save_json(HISTORY, self.history)
        except OSError as exc:
            self.log('操作记录保存失败：' + str(exc))
        self.render_history()

    def render_history(self):
        if hasattr(self, 'history_text'):
            entries = []
            for item in self.history:
                if not isinstance(item, dict):
                    continue
                lines = [item.get('time', '').replace('T', ' ') + '    ' + item.get('action', '操作记录')]
                if item.get('version'):
                    lines.append(f'v{item["version"]} / {item.get("slot", "")}    ·    {item.get("image_bytes", 0) / 1024:.1f} KB')
                for key, title in [('destination', '写入位置'), ('path', '升级包'), ('log', '完整日志'),
                                   ('previous_package_backup', '原包备份'), ('reason', '原因'), ('sha256', 'SHA-256')]:
                    if item.get(key):
                        lines.append(title + '：' + str(item[key]))
                entries.append('\n'.join(lines))
            self.history_text.setPlainText('\n\n' + ('\n\n' + '─' * 50 + '\n\n').join(entries) if entries else '暂时没有记录。完成制作、校验或写入后，结果会显示在这里。')

    def open_package_folder(self):
        if self.package:
            QDesktopServices.openUrl(QUrl.fromLocalFile(str(Path(self.package['path']).parent)))

    def open_journal(self):
        path = Path(self.project.text()) / 'Docs/Engineering/03_排障案例.html'
        if path.is_file():
            QDesktopServices.openUrl(QUrl.fromLocalFile(str(path)))
        else:
            self.notify('未找到排障案例册，请在设置中核对工程目录。', True)

    def open_help(self):
        QDesktopServices.openUrl(QUrl.fromLocalFile(str(core.RESOURCES / '使用说明.html')))

    def dragEnterEvent(self, event):
        if not self.job and event.mimeData().hasUrls():
            urls = event.mimeData().urls()
            if len(urls) == 1 and urls[0].isLocalFile() and Path(urls[0].toLocalFile()).suffix.lower() in ('.hex', '.ltu'):
                event.acceptProposedAction()

    def dropEvent(self, event):
        if self.job:
            return
        path = event.mimeData().urls()[0].toLocalFile()
        if Path(path).suffix.lower() == '.hex':
            self.hex_path.setText(path)
            self.select_page(0)
        else:
            self.package_path.setText(path)
            self.select_page(1)
        event.acceptProposedAction()

    def closeEvent(self, event):
        if self.job:
            self.close_pending = True
            if self.busy_kind == 'build':
                self.cancel_build()
            self.notify('正在结束当前操作，完成清理后关闭窗口。')
            event.ignore()
        else:
            self.save_settings()
            event.accept()


def main():
    # Test the actual portable verification runtime without opening a window or
    # touching hardware; paths are explicit and the report contains public data.
    if len(sys.argv) == 4 and sys.argv[1] == '--verify-report':
        try:
            result = core.inspect_package(sys.argv[2])
            core.save_json(sys.argv[3], {'ok': True, **result})
            return 0
        except Exception as exc:
            core.save_json(sys.argv[3], {'ok': False, 'error': str(exc)})
            return 1
    app = QApplication(sys.argv)
    app.setStyle('Fusion')
    app.setStyleSheet(STYLE)
    app.setFont(QFont('Microsoft YaHei UI', 10))
    window = Studio()
    if len(sys.argv) == 2 and Path(sys.argv[1]).is_file():
        path = Path(sys.argv[1])
        if path.suffix.lower() == '.hex':
            window.hex_path.setText(str(path))
        elif path.suffix.lower() == '.ltu':
            window.package_path.setText(str(path))
            window.select_page(1)
    window.show()
    return app.exec()


if __name__ == '__main__':
    sys.exit(main())
