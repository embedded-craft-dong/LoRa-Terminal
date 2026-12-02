/** @learning 双语阅读注释 / Bilingual reading notes
 * 文件 / File: Application/Contracts/include/app_settings.h
 * ZH: 系统设置与延迟持久化。合并频繁编辑减少写卡；加载旧数据时保护已经发生的新编辑。
 * EN: System settings and deferred persistence.
 * 上下文 / Context: 只声明边界；具体线程与参数约定看实现及接口原有注释。 / Declarations define boundaries; implementations specify execution context.
 * 学习入口 / Guide: Docs/Learning/index.html
 */
#ifndef APP_SETTINGS_H /* 防止设置快照类型和掩码重复定义。 */
#define APP_SETTINGS_H /* 设置包含保护。 */
#include "app_preferences.h" /* 复用领域层设置值，不让服务自己维护另一套结构。 */
#define APP_SETTING_BRIGHTNESS 1U /* 亮度字段掩码第0位。 */
#define APP_SETTING_VOLUME 2U /* 音量字段掩码第1位，可与亮度按位或合并。 */
#define APP_SETTING_ORIENTATION 4U /* 当前横竖屏字段第2位。 */
#define APP_SETTING_CITIES 8U /* 城市数量、选中索引和全部城市数组作为第3位的一组。 */
#define APP_SETTING_IDLE_MODE 16U /* 电池空闲AOD/STOP选择第4位。 */
#define APP_SETTING_AUTO_ROTATE 32U /* 自动旋转开关第5位，不等同当前方向位。 */
typedef struct /* 定义带状态的设置快照，值与持久化进度一起给读者。 */
{
    app_preferences_t value; /* 拥有完整设置副本，不是指向服务内部数据的可改指针。 */
    uint32_t revision; /* RAM修订号，每次接受修改/完成加载等更新，用于识别保存中途的新改动。 */
    bool loaded, dirty, storage_error; /* loaded表示加载阶段已结束，dirty表示RAM还需保存，storage_error表示最近保存错误；三个bool可独立组合，不是互斥状态。 */
} app_settings_snapshot_t; /* 快照类型名。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：启动/初始化（app_settings_start）。
 * EN: System settings and deferred persistence: start/initialize (app_settings_start).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_settings_start(void); /* 创建锁并初始化默认值，尚未承诺SD读取完成。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：读取（app_settings_read）。
 * EN: System settings and deferred persistence: read (app_settings_read).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_settings_read(app_settings_snapshot_t *view); /* 非阻塞尝试复制快照，false时调用者不能把未更新输出当新值。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：更新（app_settings_update）。
 * EN: System settings and deferred persistence: update (app_settings_update).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_settings_update(const app_preferences_t *value, unsigned mask); /* 仅更新mask指定的字段，并对合并结果整体校验；成功是RAM接收，不是落盘完成。 */
/* UI task owns the persistence state machine; values are copied under a mutex. */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：推进一个状态机步骤（app_settings_step）。
 * EN: System settings and deferred persistence: advance one state-machine step (app_settings_step).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
void app_settings_step(void); /* 推进异步加载/保存状态机，应由确定的所有者调用，不能多任务随意同时调用。 */
/** @learning 双语阅读注释 / Bilingual reading notes
 * ZH: 系统设置与延迟持久化：判断空闲状态（app_settings_idle）。
 * EN: System settings and deferred persistence: check idle state (app_settings_idle).
 * 声明 / Declaration: 此处不执行；参数和结果由实现定义。 / No execution here; follow the implementation for parameter/result handling.
 */
bool app_settings_idle(void); /* persistence owner only */ /* 查询是否没有必须等待的保存流程，无卡时允许脏设置暂留RAM。 */
#endif /* 结束设置服务契约头保护。 */
