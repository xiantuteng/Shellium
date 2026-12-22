#include "app/FirstRunOnboarding.h"

#include "core/HostRecord.h"
#include "storage/ApplicationDatabase.h"

#include <QStringList>

namespace {

/**
 * @brief 在一组 settings 键中查找任意已写入的升级痕迹。
 * @param database 已初始化数据库，不可为空。
 * @param keys 待检查的稳定键名。
 * @param errorMessage 读取失败时接收原因；可为空。
 * @return 任一键已存在返回 true；全部缺失返回 false；查询失败返回 false 并写错误。
 */
bool hasAnySetting(ApplicationDatabase *database,
                   const QStringList &keys,
                   QString *errorMessage)
{
    for (const QString &key : keys) {
        QString settingError;
        const auto value = database->setting(key, &settingError);
        if (!settingError.isEmpty()) {
            if (errorMessage != nullptr) {
                *errorMessage = settingError;
            }
            return false;
        }
        if (value.has_value()) {
            return true;
        }
    }
    return false;
}

} // namespace

/**
 * @brief 返回 settings 表中记录向导是否已经结束的稳定键。
 * @return 固定键名 onboarding/first_run_completed。
 */
QString FirstRunOnboarding::completedSettingKey()
{
    return QStringLiteral("onboarding/first_run_completed");
}

/**
 * @brief 判断数据库是否已经包含升级前留下的用户数据。
 * @param database 已初始化数据库。
 * @param errorMessage 查询失败时接收原因；可为空。
 * @return 发现主机、历史、工作区、外观设置、保险库或安全配置时返回 true。
 *
 * 查询失败时返回 false，调用方不得把失败当成“全新安装”去弹向导。
 */
bool FirstRunOnboarding::hasExistingUserData(ApplicationDatabase *database, QString *errorMessage)
{
    // 空指针不能当成“没有数据”，否则调用方会误以为这是全新安装并弹出向导。
    if (database == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("database is null");
        }
        return false;
    }

    bool queryOk = false;
    const QList<HostRecord> hosts = database->searchHosts(QString(), &queryOk, errorMessage);
    if (!queryOk) {
        return false;
    }
    if (!hosts.isEmpty()) {
        // 只要主机库里已有记录，就说明不是第一次安装，必须跳过向导。
        return true;
    }

    const QList<ConnectionHistoryEntry> history =
        database->recentConnections(1, QString(), &queryOk, errorMessage);
    if (!queryOk) {
        return false;
    }
    if (!history.isEmpty()) {
        // 即使主机后来被删掉，只要留下过连接历史，也按升级用户处理。
        return true;
    }

    const QList<WorkspaceRecord> workspaces = database->listWorkspaces(&queryOk, errorMessage);
    if (!queryOk) {
        return false;
    }
    if (!workspaces.isEmpty()) {
        // 保存过工作区说明用户已经在用多标签布局，不能再弹出首次配置。
        return true;
    }

    // 旧版本可能从未添加主机，但用户已经创建过主密码。main() 把 vault_metadata 视为
    // “明确启用过保险库”；向导若漏判，仅有保险库的升级用户会被当成全新安装。
    QString vaultError;
    const auto vault = database->vaultConfiguration(&vaultError);
    if (!vaultError.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = vaultError;
        }
        return false;
    }
    if (vault.has_value()) {
        return true;
    }

    // 安全开关键或本机凭据密钥一旦写过，同样说明不是首次安装。全新安装在用户进入设置
    // 并主动配置保险库之前，这些键通常不存在。
    QString securityError;
    if (hasAnySetting(database,
                      {QStringLiteral("security/vault_password_enabled"),
                       QStringLiteral("security/local_credential_key")},
                      &securityError)) {
        return true;
    }
    if (!securityError.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = securityError;
        }
        return false;
    }

    // 外观和终端设置一旦被旧版本写过，就说明用户已经用过本应用。全新安装在向导完成前
    // 这些键通常不存在，因为设置服务 load() 不会把默认值写回数据库。
    return hasAnySetting(database,
                         {QStringLiteral("appearance/language"),
                          QStringLiteral("appearance/theme"),
                          QStringLiteral("terminal/font_family"),
                          QStringLiteral("terminal/font_size"),
                          QStringLiteral("terminal/default_local_shell")},
                         errorMessage);
}

/**
 * @brief 判断本次启动是否应弹出首次配置对话框。
 * @param database 已初始化数据库；为空时返回 false。
 * @param uiPreviewMode true 表示 UI 预览。
 * @param secureCrtLaunch true 表示 SecureCRT 兼容入口。
 * @param testHarness true 表示自动化测试进程。
 * @param errorMessage 读取失败时接收原因；可为空。
 * @return 仅全新安装且未被排除时返回 true。
 *
 * 升级用户会尝试写入完成标记；写入失败仍不弹窗。
 */
bool FirstRunOnboarding::shouldPresent(ApplicationDatabase *database,
                                       const bool uiPreviewMode,
                                       const bool secureCrtLaunch,
                                       const bool testHarness,
                                       QString *errorMessage)
{
    // 预览截图、SecureCRT 直连和自动化测试都不能被模态向导挡住；这些路径也不写完成标记，
    // 以免测试库或预览库污染真实用户的首次启动状态。
    if (database == nullptr || uiPreviewMode || secureCrtLaunch || testHarness) {
        return false;
    }

    QString settingError;
    const auto completed = database->setting(completedSettingKey(), &settingError);
    if (!settingError.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = settingError;
        }
        return false;
    }
    if (completed.has_value()
        && (completed->trimmed() == QLatin1String("1")
            || completed->compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0)) {
        // Continue、Skip 和 Esc 关闭都会写成该标记，下次启动不得再次打断。
        return false;
    }

    QString dataError;
    if (hasExistingUserData(database, &dataError)) {
        // 升级路径：静默落完成标记。即使写失败，也不能把老用户挡在向导后面。
        QString markError;
        markCompleted(database, &markError);
        return false;
    }
    if (!dataError.isEmpty()) {
        if (errorMessage != nullptr) {
            *errorMessage = dataError;
        }
        return false;
    }
    return true;
}

/**
 * @brief 把向导标记为已完成或已跳过。
 * @param database 已初始化数据库。
 * @param errorMessage 写入失败时接收原因；可为空。
 * @return 写入成功返回 true。重复调用是幂等的。
 */
bool FirstRunOnboarding::markCompleted(ApplicationDatabase *database, QString *errorMessage)
{
    // 完成标记必须落库：只放内存的话，进程重启后向导会再次弹出。
    if (database == nullptr) {
        if (errorMessage != nullptr) {
            *errorMessage = QStringLiteral("database is null");
        }
        return false;
    }
    return database->setSetting(completedSettingKey(), QStringLiteral("1"), errorMessage);
}
