"""ZH: 构建无需网络的分层/逐行教程。EN: Build an offline architecture and line-by-line guide."""
import sys,json,re,ast,html,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent/'Learning'))
from common import *
from chapters import CHAPTERS
from critical import RULES
DEST=ROOT/'Docs/Learning'
VARS={
'epoch':'本轮低功耗请求代号；防止旧确认进入新一轮',
'generation':'SD挂载代次；拒绝已拔出卷的旧事务',
'revision':'内存数据版本；识别读取/保存期间的编辑',
'save_revision':'保存快照对应的版本；不能用它覆盖后来编辑',
'dirty':'内存内容尚未被可靠保存的标志',
'pending':'已有请求尚未取回完成结果，不能重复提交',
'acknowledged':'任务确认位图，每个任务占一个二进制位',
'offset_bytes':'文件内的字节位置，不是字符编号',
'size_bytes':'本次数据长度，单位字节',
'file_size_bytes':'文件总字节长度，用于头/范围校验',
'candidate_pressed':'消抖候选电平，还不是稳定按键状态',
'stable_pressed':'消抖后已确认的按下状态',
'candidate_since_ms':'候选电平开始稳定的毫秒时刻',
'pressed_since_ms':'本次确认按下的毫秒时刻',
'long_reported':'本次按压是否已发出长按事件',
'armed':'开机按住的按键先释放，之后才允许正常动作',
's_lock':'本模块共享状态的互斥锁句柄',
'completion':'DMA完成通知信号量；收到后仍要检查错误',
'buffer':'数据缓冲；容量和DMA生命周期需要一起检查',
'crc':'CRC检错值；不是加密或身份认证',
'path':'文件路径字符串，需符合长度和相对路径规则',
'state':'状态机当前位置，决定这一轮允许执行什么',
'used':'当前已用数量；与对应数组容量比较',
'capacity':'允许写入的总容量，通常包含字符串结束零字节',
'out':'输出对象/缓冲指针；调用者提供空间',
'now_ms':'当前毫秒计数，可能发生32位回绕',
'started_ms':'记录操作开始时刻，用于持续时间判断',
'stack_size':'任务栈预算，此CMSIS接口的单位是字节',
'priority':'任务调度优先级，不是NVIC中断优先级',
'handle':'CubeMX/HAL资源句柄，不是重新创建的外设',
'address':'目标地址；I2C接口处是7位地址，Flash处是存储地址',
'length':'本次长度，确切单位由接口签名/相邻代码决定',
'slot':'槽号；持久化副本槽与OTA槽属于不同协议',
'sequence':'序号，用于新旧记录或协议进度比较',
'second':'秒字段/局部比较变量，结合所属函数区分',
'pixels':'像素数组；RGB565每像素占2字节',
'landscape':'横屏设置或判定结果',
'key':'密钥或按键相关值，具体含义由所属模块决定',
'fault_hint':'充电STAT异常提示，不是已确认的硬件故障码'}
CALLS={
'osDelay':'让当前任务阻塞指定tick，给其他就绪任务运行机会；不是CPU空转。',
'osMutexAcquire':'尝试取得互斥锁；第二参数是等待tick，0表示不等待，osWaitForever表示无限等待。',
'osMutexRelease':'释放互斥锁，让等待该资源的任务有机会继续。',
'osSemaphoreAcquire':'消费一个通知令牌；需检查返回值区分完成与超时。',
'osSemaphoreRelease':'释放一个通知令牌；这里不携带传输数据。',
'osThreadNew':'创建任务，入口、参数和属性决定该任务如何启动。',
'osMessageQueuePut':'把固定大小消息复制进队列；队列满时可能失败。',
'osMessageQueueGet':'取一个消息副本；这里是否等待取决于最后一个参数。',
'osMessageQueueNew':'为固定容量、固定消息尺寸创建队列。',
'memset':'把指定字节区域填成同一个值；清零请求可消除未初始化字段。',
'memcpy':'复制给定字节数，调用者负责容量；源与目标不能重叠。',
'memmove':'复制允许重叠的区域，常用于把历史记录向前移动。',
'memcmp':'比较原始字节；返回0才表示相等。',
'strlen':'计算结束零字节之前的字节数，不是Unicode字符数。',
'strcmp':'比较以零结尾的字符串；返回0表示相同。',
'strncmp':'至多比较指定数量的字节，常用于检查前缀。',
'snprintf':'向有容量限制的字符串格式化写入；返回所需长度，要检查截断。',
'strcpy':'复制含结束零字节的字符串；它不检查目标容量。',
'assert':'测试断言；条件不成立时停止测试，不是用户可恢复错误处理。',
'app_storage_submit':'提交按值文件请求；true是入队成功，并非SD操作成功。',
'app_storage_take':'取已完成的回复并释放通道；false表示当前还没有可取回复。',
'app_runtime_progress':'报告任务已推进，供监督判断停滞。',
'app_runtime_post':'把输入事件复制进队列；队列满会统计丢失。',
'app_power_ack':'确认本任务已为指定epoch停稳。',
'app_platform_time_ms':'读取平台毫秒计数；做持续时间判断时需考虑回绕。',
'lv_disp_flush_ready':'告知LVGL这次像素缓冲可以复用；必须晚于真正传输完成。',
'lv_timer_handler':'运行LVGL定时器/输入/绘制工作；只从UI拥有者调用。',
'lv_label_set_text_static':'标签借用文本指针，不复制；文本必须持续有效。',
'lv_label_set_text':'设置标签文字，LVGL管理其文本存储，可能分配堆内存。',
'lv_obj_del':'删除控件及其子对象；保存的对象指针随后不能再解引用。',
'f_sync':'要求文件系统同步；失败不能当作可靠保存。',
'f_close':'关闭文件并处理文件系统状态；检查返回值。',
'HAL_I2C_Mem_Read_DMA':'启动硬件I2C寄存器读取DMA；返回后数据通常尚未完成。',
'HAL_I2C_Mem_Write_DMA':'启动硬件I2C寄存器写入DMA；源缓冲不能提前失效。',
'HAL_DMA_Abort':'停止对应DMA流；恢复/复用缓冲前要处理已在途传输。',
'__DMB':'内存屏障，约束内存访问顺序；不是互斥锁。',
'LifeCore_Time':'把校验过的日期换成项目使用的秒计数，便于提醒比较。'}

def explain(line,number,p,f=None):
    """ZH: 对实际行生成语法/数据流提示。EN: Explain actual line syntax and referenced contracts."""
    s=line.strip();m=module(p);notes=[]
    if not s:return '空行：只用于分组和阅读，没有运行期动作。'
    if s.startswith(('/*','*','//','# @learning','# ZH:','# EN:')):return '注释：供人阅读，C注释不生成机器指令。' if p.suffix!='.py' else 'Python注释：不会执行；下面的语句才定义行为。'
    if p.suffix=='.py':
        if s.startswith('#'):return 'Python注释，不执行。'
        if s.startswith(('import ','from ')):return '加载电脑端模块/名称，让后面的工具代码能使用它；这不在MCU上执行。'
        if s.startswith('def '):return '定义Python函数，定义时不运行函数体；调用时才进入缩进块。'
        if s.startswith('class '):return '定义类，把有关数据和方法组织在一起。'
        if 'subprocess.run' in s:notes.append('启动外部编译器/测试命令；check=True会把非零退出码变为异常。')
        if 'write_text' in s or 'write_bytes' in s:notes.append('向指定文件写入内容；路径来自项目目录，注意该操作会更新已有文件。')
        if 'read_text' in s or 'read_bytes' in s:notes.append('读取文件；文本编码和字节内容是两种不同接口。')
    if s.startswith('#include'):return '编译期包含这个头文件的声明/宏；不是运行期调用，也不会在这里初始化外设。'
    if s.startswith(('#ifndef','#ifdef','#if ')):return '条件编译入口：决定这段源码是否交给编译器。头文件保护用于避免重复展开。'
    if s.startswith(('#endif','#else','#elif')):return '条件编译分支/结束，控制的是编译输入，不是运行期if。'
    if s.startswith('#define'):return '预处理宏定义：后续使用名称时展开其值/表达式；注意单位和无符号后缀U/UL。'
    if s.startswith('#undef'):return '取消此前宏定义，以便用户接入块重新指定配置。'
    if f and number==f['line']:
        zh,en=purpose(f,p);return '函数定义入口：'+zh+' 参数按括号中的类型传入；指针传地址，不自动复制其所指内容。'
    if s in ('{','};','}',')',');','];',']', 'else'):
        return {'{':'开始一个作用域/代码块；局部变量的可见范围受此边界约束。','}':'结束当前代码块；是否结束函数，要看它对应的左大括号。','};':'结束结构体、枚举或初始化定义；分号结束声明。','else':'前面的if条件不成立时，执行此分支。'}.get(s,'关闭前面跨行的括号/列表；与上一行合起来才是完整语句。')
    if re.match(r'(?:else\s+)?if\s*\(',s):notes.append('条件判断：只有括号表达式为真才执行后续语句；&&/||会短路求值。')
    if s.startswith(('for ','for(')):notes.append('循环：初始化只做一次；每轮先检查条件，执行循环体后更新计数。确认边界使用<还是<=。')
    if s.startswith(('while ','while(')):notes.append('条件循环：条件持续为真就继续，必须观察体内进度或超时，避免死循环。')
    if s.startswith('switch'):notes.append('按状态/枚举值选择case分支；状态机把一次长流程拆为多轮推进。')
    if s.startswith('case '):notes.append('匹配switch当前值时进入此分支；通常到break才退出，不自动按缩进退出。')
    if s.startswith('default:'):notes.append('没有case匹配时的兜底分支；检查它是拒绝、忽略还是清理。')
    if s.startswith('return'):notes.append('立即返回调用者：'+s.removeprefix('return').rstrip(';')+'。返回值的“成功”语义由本函数接口决定。')
    if s.startswith('break'):notes.append('退出最近一层switch或循环，继续后面的代码。')
    if s.startswith('continue'):notes.append('跳过本轮剩余代码，进入下一轮循环。')
    if s.startswith('typedef'):notes.append('定义类型别名；这里描述数据形状，不分配业务实例或执行动作。')
    if s.startswith(('static ','const ','uint','int ','unsigned ','bool ','char ','float ','double ','app_')) and '(' not in s and not s.startswith('return'):
        notes.append('声明/定义数据：类型控制大小和符号；static对象跨调用保留，const限制通过该名称修改。')
    for call in dict.fromkeys(re.findall(r'\b([A-Za-z_]\w*)\s*\(',s)):
        if call in CALLS:notes.append(call+'：'+CALLS[call])
        elif call.startswith('lv_'):notes.append(call+'：LVGL控件/样式操作，属于UI线程；点击函数名可查本工程调用上下文。')
        elif call.startswith(('app_','BootAB_','Update_','LCD_','ScreenBus_','FT6336_')):notes.append(call+'：调用项目接口，沿函数索引查看实现；这行的结果仍需由调用方处理。')
    fields=list(dict.fromkeys(re.findall(r'\b(?:s_)?[A-Za-z_]\w*\b',s)))
    for word in fields:
        key=word if word in VARS else word.removeprefix('s_')
        if key in VARS:notes.append(word+'：'+VARS[key]+'。')
    if re.search(r'(?<![=!<>])=(?!=)',s):notes.append('赋值把右侧结果存到左侧；结构体赋值复制字段值，指针赋值只复制地址。')
    if '(uint32_t)' in s and '-' in s:notes.append('显式无符号差值用于回绕安全的持续时间计算，不能简单替换为绝对时间大小比较。')
    if '<<' in s or '|=' in s or '&=' in s:notes.append('位运算逐位处理掩码/字段，区别于逻辑&&/||；先确认位宽和移位范围。')
    if p.suffix=='.inc':notes.append('模型参数数据行：常量属于相邻数组的连续元素，维度/索引/量化比例由digit_model.c解释。')
    if not notes:
        if s.endswith(';'):notes.append('完成一条语句/声明；读本行标识符及所在函数的输入输出，分号是语句边界。')
        else:notes.append('这是一个跨行表达式/声明的组成部分；与前后行合读，逗号分隔参数或数组成员，不单独触发一次业务。')
    return ' '.join(notes)

def main():
    """ZH: 生成索引和惰性渲染的逐行页。EN: Generate an index and lazily rendered line views."""
    files=[];function_index={};line_count=0
    for p in owned():
        text=p.read_text(encoding='utf-8-sig');rows=text.splitlines();fs=functions(text) if p.suffix!='.py' else []
        rel=p.relative_to(ROOT).as_posix();id=len(files)
        records=[]
        for f in fs:
            function_index.setdefault(f['name'],[]).append([id,f['line']])
            records.append({'name':f['name'],'line':f['line'],'end':text.count('\n',0,f['end'])+1,'about':purpose(f,p)[0]})
        if p.suffix=='.py':
            for node in ast.walk(ast.parse(text)):
                if isinstance(node,(ast.FunctionDef,ast.AsyncFunctionDef,ast.ClassDef)):
                    records.append({'name':node.name,'line':node.lineno,'end':node.end_lineno,'about':ast.get_docstring(node) or '电脑端工具函数，见下面的流程和路径处理。'})
                    function_index.setdefault(node.name,[]).append([id,node.lineno])
        explanations=[];k=0
        for n,line in enumerate(rows,1):
            while k<len(fs) and text.count('\n',0,fs[k]['end'])+1<n:k+=1
            f=fs[k] if k<len(fs) and fs[k]['line']<=n else None
            extra=[meaning for filename,needle,meaning in RULES if p.name==filename and needle in line and not line.strip().startswith(('/*','*','//'))]
            explanations.append(('关键设计：'+' '.join(extra)+' ' if extra else '')+explain(line,n,p,f))
        files.append({'path':rel,'layer':layer(p),'about':module(p),'source':rows,'notes':explanations,'functions':records,'sha256':digest(p)})
        line_count+=len(rows)
    # Generated files are readable only through their owned USER regions.
    for base in ['Core','USB_DEVICE']:
        for p in sorted((ROOT/base).rglob('*')):
            if p.suffix not in ('.c','.h'):continue
            text=p.read_text(encoding='utf8');scoped=[];notes=[]
            for m in re.finditer(r'/\* USER CODE BEGIN ([^*]+)\*/([\s\S]*?)/\* USER CODE END [^*]+\*/',text):
                if '@learning' not in m[2] and 'Product integration hook' not in m[2]:continue
                first=text.count('\n',0,m.start())+1
                scoped.extend([f'// 原文件L{first}: USER CODE {m[1]}']+m[0].splitlines())
            if scoped:
                notes=[explain(x,i+1,p) for i,x in enumerate(scoped)]
                files.append({'path':p.relative_to(ROOT).as_posix()+' [USER blocks only]','layer':'CubeMX USER','about':['产品接入块；生成器主体不展开','Product hooks only','原文件行号在每块开始处；本页显示的是节选行号。'],'source':scoped,'notes':notes,'functions':[],'sha256':digest(p)})
                line_count+=len(scoped)
    data={'chapters':CHAPTERS,'files':files,'index':function_index,'lines':line_count}
    template=(Path(__file__).parent/'Learning/template.html').read_text(encoding='utf8')
    payload=json.dumps(data,ensure_ascii=False,separators=(',',':')).replace('<','\\u003c')
    page=template.replace('/*DATA*/',payload)
    (DEST/'index.html').write_text(page,encoding='utf8')
    (DEST/'guide_manifest.json').write_text(json.dumps({'files':len(files),'lines':line_count,'chapters':len(CHAPTERS),'line_notes':'Syntax/data-flow navigation generated from source; authored architecture and critical-function explanations supplied separately.','source_hashes':{f['path']:f['sha256'] for f in files}},ensure_ascii=False,indent=2),encoding='utf8')
    assert '/*DATA*/' not in page
    print('Offline guide:',len(files),'files;',line_count,'lines;',len(CHAPTERS),'chapters;',len(page.encode('utf8')),'bytes')
if __name__=='__main__':main()
