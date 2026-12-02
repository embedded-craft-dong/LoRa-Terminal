"""ZH: 注释/教程共用的词法辅助，不解析第三方源码。EN: Lexical helpers for owned-source documentation."""
from pathlib import Path
import re,json,ast,tokenize,io,hashlib
ROOT=Path(__file__).resolve().parents[2]
CATALOG=json.loads((Path(__file__).with_name('modules.json')).read_text(encoding='utf-8-sig'))
TOKEN=re.compile(r'//[^\n]*|/\*[\s\S]*?\*/|"(?:\\[\s\S]|[^"\\])*"|\'(?:\\[\s\S]|[^\'\\])*\'')
def masked(text):
    """ZH: 保留位置，抹去注释/字符串及预处理行。EN: Mask non-code without moving offsets."""
    def spaces(m):return ''.join('\n' if c=='\n' else ' ' for c in m[0])
    result=TOKEN.sub(spaces,text)
    return re.sub(r'(?m)^\s*#[^\n]*(?:\\\n[^\n]*)*',spaces,result)
def tokens(text):
    """ZH: 保留字符串，忽略注释与空白比较C记号。EN: Compare C tokens, retaining literals."""
    text=TOKEN.sub(lambda m:' ' if m[0].startswith(('//','/*')) else m[0],text)
    return re.findall(r'"(?:\\[\s\S]|[^"\\])*"|\'(?:\\[\s\S]|[^\'\\])*\'|[A-Za-z_]\w*|0[xX][0-9a-fA-F]+|\d+(?:\.\d*)?(?:[eE][+-]?\d+)?[uUlLfF]*|>>=|<<=|->|\+\+|--|&&|\|\||==|!=|<=|>=|<<|>>|\+=|-=|\*=|/=|%=|&=|\|=|\^=|[^\s]',text)
def functions(text):
    """ZH: 找顶层函数定义及范围；不把if/宏当函数。EN: Locate top-level definitions only."""
    s=masked(text);depth=0;boundary=0;result=[];current=None
    pattern=re.compile(r'(?P<ret>(?:(?:static|inline|const|unsigned|signed|long|struct)\s+)*[A-Za-z_]\w*(?:\s+|\s*\*+\s*))(?P<name>[A-Za-z_]\w*)\s*\((?P<args>[^;{}]*)\)\s*$')
    for i,c in enumerate(s):
        if c=='{':
            if depth==0:
                m=pattern.search(s[boundary:i])
                if m:
                    start=boundary+m.start();current=dict(name=m['name'],args=text[boundary+m.start('args'):boundary+m.end('args')],ret=m['ret'].strip(),start=start,brace=i,line=text.count('\n',0,start)+1)
            depth+=1
        elif c=='}':
            depth-=1
            if depth==0:
                if current:current.update(end=i+1);result.append(current);current=None
                boundary=i+1
        elif c==';' and depth==0:boundary=i+1
    return result

def owned():
    """ZH: 明确选取自写目录，排除组件与生成文件。EN: Explicit ownership allow-list."""
    files=[]
    for folder in ['Application','Platform/STM32','Shared','Bootloader/Src']:
        files += [p for p in (ROOT/folder).rglob('*') if p.suffix in ('.c','.h','.inc')]
    files += [p for p in (ROOT/'Tools').iterdir() if p.suffix in ('.py','.c') and p.name not in ('annotate_project.py','build_learning_guide.py')]
    files += [p for p in (ROOT/'Tests').iterdir() if p.suffix in ('.c','.h')]
    files += [p for p in (ROOT/'Tests/stubs').rglob('*') if p.suffix in ('.c','.h')]
    return sorted(files,key=lambda p:p.relative_to(ROOT).as_posix())

def module(p):
    """ZH: 选择最长名称匹配的职责说明。EN: Pick the most specific module description."""
    stem=p.stem
    if 'Tests' in p.parts:
        target=stem.removeprefix('test_');return [target+' 主机测试替身/断言','Host test fixtures and assertions for '+target,'测试通过表示这些输入和故障路径通过，不代表真实外设已经验证。']
    if p.suffix=='.py' or p.name=='signing_helper.c':return [stem+' 工程工具','Project tool: '+stem,'在电脑上运行，输入/路径/退出状态要检查；不会成为FreeRTOS中的一个任务。']
    if stem=='digit_weights':return ['数字模型量化参数','Quantized digit-model parameters','只读训练结果；逐个常量的意义由矩阵维度和缩放系数共同决定，不是手写业务分支。']
    matches=[k for k in CATALOG if stem==k or stem.startswith(k+'_')]
    if matches:return CATALOG[max(matches,key=len)]
    return [stem+' 接口/辅助模块','Interface/helper module: '+stem,'在对应实现及调用点之间阅读，声明本身不执行动作。']

def layer(p):
    """ZH: 教程层级导航。EN: Layer navigation for the guide."""
    parts=p.parts
    for k in ['Contracts','Domain','Presentation','Runtime','Services','Platform','Shared','Bootloader','Tests','Tools']:
        if k in parts:return k
    return 'Other'
OWNERS={
 'Domain':('调用方持有状态；纯算法不自行调度或访问硬件。','Caller-owned state; algorithms do not schedule tasks or access hardware.'),
 'Presentation':('由UI任务创建/修改LVGL对象；异步服务返回快照。','The UI task owns LVGL objects; asynchronous services return snapshots.'),
 'Services':('通过服务接口协调业务；状态机、锁和拥有者约定需一起阅读。','Services coordinate work; read state machines, locks and ownership together.'),
 'Contracts':('只声明边界；具体线程与参数约定看实现及接口原有注释。','Declarations define boundaries; implementations specify execution context.'),
 'Runtime':('启动时装配任务；共享快照使用短临界区。','Assemble tasks at startup; protect shared snapshots with short critical sections.'),
 'Platform':('此层连接HAL/寄存器；任务函数与中断回调上下文不同。','This layer connects HAL/registers; task functions and ISR callbacks differ.'),
 'Shared':('Bootloader和应用共用的数据/算法，不能依赖UI对象。','Bootloader/application shared data and algorithms must not depend on UI objects.'),
 'Bootloader':('复位后的引导上下文，尚未进入应用RTOS任务。','Reset-time context, before application RTOS tasks.'),
 'Tests':('电脑测试环境；模拟外设不等于物理外设。','Host test context; simulated peripherals are not physical hardware.'),
 'Tools':('电脑端工具，不在MCU执行。','Host-side tooling, not MCU execution.')}
SPECIAL={
'app_runtime_start':('先初始化服务和消息队列，再按栈大小/优先级创建七个任务；任何必要资源失败即返回false。','Initialize services and the event queue before creating seven tasks; reject missing resources.'),
'app_supervisor_task':('周期检查所有任务进度、采集堆栈水位；健康时喂狗，持续健康后确认新镜像。','Check task progress and memory watermarks; feed the watchdog only when healthy and confirm a healthy image.'),
'app_storage_submit':('复制文件请求到空闲邮箱；成功仅表示入队，不表示文件操作完成。','Copy a request into an idle mailbox; acceptance does not mean file I/O completed.'),
'app_storage_take':('只取走已完成邮箱中的回复，随后通道才重新可用。','Consume a completed reply before the mailbox can be reused.'),
'app_storage_service_step':('检测SD挂载周期并轮转处理一个请求；拒绝旧generation，磁盘执行放在锁外。','Detect media changes and process one request fairly; reject stale generations and perform I/O outside the lock.'),
'app_journal_step':('推进加载/写入/同步/关闭/读回状态；保存的是快照，revision变化时保留新的dirty。','Advance load/write/sync/close/readback; a changed revision keeps newer edits dirty.'),
'app_media_call':('提交一次媒体事务并让出CPU等待回复；最多等待4秒，超时后隔离旧事务而不是立即复用。','Submit one media request and yield while waiting; after four seconds quarantine the old transaction.'),
'app_i2c_transfer':('校验7位地址和长度；持总线锁用SRAM中转启动DMA，等待完成，错误时恢复控制器。','Validate a seven-bit address and size; lock the bus, use SRAM DMA staging, await completion and recover on error.'),
'app_key_update':('候选电平稳定30ms后提交变化；按下1800ms只报告一次长按，释放决定是否产生短按。','Commit a level after 30 ms debounce; report a 1800 ms hold once and distinguish release from click.'),
'app_ui_task':('初始化显示/输入后持续推进LVGL和UI拥有的业务；休眠前等待所有UI资源静默。','Initialize display/input, then advance LVGL and UI-owned work; quiesce UI resources before sleep.'),
'app_power_ack':('仅接受本轮epoch的任务确认，并把任务编号对应位置1。','Accept an acknowledgement only for the current epoch and set the task bit.'),
'app_power_supervise':('监督休眠握手和超时回退；必要资源确认后才调用平台低功耗动作。','Supervise the sleep handshake and timeout recovery before entering platform low-power states.'),
'BootAB_Select':('选择校验有效的较新镜像；未确认镜像消耗有限尝试次数，失败回退已确认槽。','Select the newer valid image; consume bounded trial attempts and fall back to a confirmed slot.'),
'BootAB_Install':('擦写非活动槽、验证镜像和记录，最后写提交字，让未完成写入保持不可启动。','Erase/program the inactive slot, verify image/metadata and write the commit marker last.'),
'Digit_Predict':('将784个像素通过32个隐藏单元和10个输出评分，返回最高分数字并给出分差。','Evaluate 784 pixels through 32 hidden units and ten output scores; return the best digit and score margin.'),
'app_cloud_weather_copy':('只复制成功的天气结果并同时返回revision；不会把AI回复或转写当天气缓存。','Atomically copy a completed weather result and its revision, excluding AI or ASR results.')}
VERBS={'start':('启动/初始化','start/initialize'),'init':('初始化','initialize'),'read':('读取','read'),'write':('写入','write'),'step':('推进一个状态机步骤','advance one state-machine step'),'poll':('轮询推进','poll/advance'),'task':('执行任务循环','run the task loop'),'valid':('校验有效性','validate'),'check':('检查','check'),'parse':('解析','parse'),'decode':('解码','decode'),'encode':('编码','encode'),'format':('格式化','format'),'copy':('复制','copy'),'update':('更新','update'),'set':('设置','set'),'get':('取得','get'),'open':('打开','open'),'close':('关闭/释放','close/release'),'cancel':('请求取消','request cancellation'),'stop':('请求停止','request stop'),'send':('发送/提交','send/submit'),'receive':('接收','receive'),'busy':('判断忙状态','check busy state'),'idle':('判断空闲状态','check idle state'),'complete':('处理完成','handle completion'),'done':('处理完成','handle completion'),'event':('响应事件','handle an event'),'action':('分派用户操作','dispatch a user action'),'button':('创建操作按钮','create an action button'),'refresh':('刷新状态','refresh state'),'load':('加载','load'),'save':('保存','save'),'crc':('计算循环冗余校验','calculate CRC'),'checksum':('计算校验值','calculate checksum'),'seal':('补齐记录元数据和校验','seal record metadata and checksum'),'main':('程序/测试入口','program/test entry')}
def purpose(f,p):
    """ZH: 已审阅的关键函数优先，其余给出符号和所在职责。EN: Prefer reviewed explanations."""
    if f['name'] in SPECIAL:return SPECIAL[f['name']]
    words=re.findall('[A-Z]?[a-z]+|[A-Z]+(?=[A-Z]|$)',f['name'].replace('_',' '))
    hit=next((VERBS[w.lower()] for w in reversed(words) if w.lower() in VERBS),None)
    m=module(p)
    if hit:return (f'{m[0]}：{hit[0]}（{f["name"]}）。',f'{m[1]}: {hit[1]} ({f["name"]}).')
    return (f'{m[0]}中的辅助函数 {f["name"]}；具体数据流见下面的调用和返回分支。',f'Helper {f["name"]} in {m[1]}; see calls and return branches for its data flow.')

def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
