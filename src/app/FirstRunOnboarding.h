#pragma once

#include <QString>

class ApplicationDatabase;

/**
 * @brief 首次启动配置向导的展示判定与完成状态持久化。
 *
 * 完成标记写在 SQLite settings 表，而不是只放内存：用户按 Esc 关闭也视为已经看过，
 * 下次启动不得再次打断。升级用户若库里已有主机、历史、工作区、外观设置、保险库元数据
 * 或安全配置，说明不是全新安装，必须静默把向导标为完成，避免老用户突然被要求重新配置。
 */
class FirstRunOnboarding final {
public:
    /** @brief settings 表中记录向导是否已经结束的稳定键。 */
    static QString completedSettingKey();

    /**
     * @brief 判断本次启动是否应弹出首次配置对话框。
     * @param database 已初始化数据库；为空时返回 false。
     * @param uiPreviewMode true 表示 UI 预览，禁止弹窗以免污染截图。
     * @param secureCrtLaunch true 表示本次由 SecureCRT 兼容入口拉起，应直接开会话。
     * @param testHarness true 表示自动化测试进程，禁止模态框堵住用例。
     * @param errorMessage 读取设置失败时接收原因；可为空。此时返回 false，避免在数据库
     *        故障时反复弹窗。
     * @return 仅全新安装且未被上述场景排除时返回 true。
     *
     * 若判定为升级用户，本函数会尝试写入完成标记；写入失败只记录错误，仍不弹窗。
     */
    [[nodiscard]] static bool shouldPresent(ApplicationDatabase *database,
                                            bool uiPreviewMode,
                                            bool secureCrtLaunch,
                                            bool testHarness,
                                            QString *errorMessage = nullptr);

    /**
     * @brief 把向导标记为已完成或已跳过。
     * @param database 已初始化数据库。
     * @param errorMessage 写入失败时接收原因；可为空。
     * @return 写入成功返回 true。
     *
     * Continue、Skip 与 Esc 关闭都应调用本函数。重复调用是幂等的。
     */
    static bool markCompleted(ApplicationDatabase *database, QString *errorMessage = nullptr);

    /**
     * @brief 判断数据库是否已经包含升级前留下的用户数据。
     * @param database 已初始化数据库。
     * @param errorMessage 查询失败时接收原因；可为空。
     * @return 存在主机、连接历史、工作区、外观/终端设置、vault_metadata 或安全配置时
     *         返回 true。查询失败时返回 false 并写入 errorMessage。
     */
    [[nodiscard]] static bool hasExistingUserData(ApplicationDatabase *database,
                                                  QString *errorMessage = nullptr);
};
