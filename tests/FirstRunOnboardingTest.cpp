#include "app/FirstRunOnboarding.h"

#include "core/HostRecord.h"
#include "storage/ApplicationDatabase.h"

#include <QDateTime>
#include <QTest>

/**
 * @brief 首次启动向导的展示条件与完成标记。
 *
 * 使用内存数据库，不触碰用户真实数据。覆盖全新安装、跳过/完成后不再弹出、升级用户
 * 静默完成，以及预览/SecureCRT/测试进程排除。
 */
class FirstRunOnboardingTest final : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    /** @brief 空库且非排除场景时应弹出向导。 */
    void freshInstallShouldPresent();
    /** @brief 标记完成后不得再次弹出。 */
    void completedFlagSuppressesPrompt();
    /** @brief 已有主机的升级库应跳过向导并写入完成标记。 */
    void existingHostsSkipAndMarkCompleted();
    /** @brief 仅有 vault_metadata 的升级库不得被当成全新安装。 */
    void existingVaultMetadataSkipsAndMarkCompleted();
    /** @brief 仅有安全配置键的升级库同样不得弹出向导。 */
    void existingSecuritySettingsSkipAndMarkCompleted();
    /** @brief 预览、SecureCRT 和测试进程都不得弹窗。 */
    void excludedLaunchModesDoNotPresent();

private:
    ApplicationDatabase *m_database = nullptr;
};

/**
 * @brief 为每个用例准备一份空的内存数据库。
 *
 * 无参数、无返回值。初始化失败时立即让当前用例失败，避免后续断言建立在坏库上。
 */
void FirstRunOnboardingTest::init()
{
    m_database = new ApplicationDatabase(ApplicationDatabase::inMemoryPath());
    QString error;
    QVERIFY2(m_database->initialize(&error), qPrintable(error));
}

/**
 * @brief 释放本用例的内存数据库。
 *
 * 无参数、无返回值。每个用例独享连接，避免完成标记泄漏到下一用例。
 */
void FirstRunOnboardingTest::cleanup()
{
    delete m_database;
    m_database = nullptr;
}

/**
 * @brief 空库且非排除场景时应弹出向导。
 *
 * 无参数、无返回值。
 */
void FirstRunOnboardingTest::freshInstallShouldPresent()
{
    QVERIFY(FirstRunOnboarding::shouldPresent(m_database, false, false, false));
}

/**
 * @brief 标记完成后不得再次弹出。
 *
 * 无参数、无返回值。
 */
void FirstRunOnboardingTest::completedFlagSuppressesPrompt()
{
    QString error;
    QVERIFY2(FirstRunOnboarding::markCompleted(m_database, &error), qPrintable(error));
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, false, false, false));
}

/**
 * @brief 已有主机的升级库应跳过向导并写入完成标记。
 *
 * 无参数、无返回值。
 */
void FirstRunOnboardingTest::existingHostsSkipAndMarkCompleted()
{
    HostRecord host;
    host.id = QStringLiteral("host-1");
    host.kind = HostNodeKind::Host;
    host.name = QStringLiteral("edge");
    host.host = QStringLiteral("192.0.2.10");
    QString error;
    QVERIFY2(m_database->saveHost(host, &error), qPrintable(error));
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, false, false, false));
    const auto completed = m_database->setting(FirstRunOnboarding::completedSettingKey(), &error);
    QVERIFY2(completed.has_value(), qPrintable(error));
    QCOMPARE(completed.value(), QStringLiteral("1"));
}

/**
 * @brief 构造一份可通过完整性校验的保险库公开配置。
 * @return 含算法、盐值、校验块和时间戳的配置；不含主密码或会话密钥。
 */
VaultConfiguration sampleVaultConfiguration()
{
    VaultConfiguration configuration;
    configuration.formatVersion = 1;
    configuration.kdfAlgorithm = QStringLiteral("argon2id13");
    configuration.salt = QByteArray(16, '\x31');
    configuration.verifier = QByteArray(40, '\x42');
    const QDateTime created = QDateTime::fromString(QStringLiteral("2026-08-08T01:02:03.004Z"),
                                                    Qt::ISODateWithMs);
    configuration.createdAt = created;
    configuration.updatedAt = created;
    return configuration;
}

/**
 * @brief 仅创建过主密码、从未添加主机的升级用户不得看到首次向导。
 *
 * 无参数、无返回值。使用内存库写入 vault_metadata，不触碰用户真实保险库。
 */
void FirstRunOnboardingTest::existingVaultMetadataSkipsAndMarkCompleted()
{
    QString error;
    QVERIFY2(m_database->saveVaultConfiguration(sampleVaultConfiguration(), &error),
             qPrintable(error));
    QVERIFY(FirstRunOnboarding::hasExistingUserData(m_database, &error));
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, false, false, false));
    const auto completed = m_database->setting(FirstRunOnboarding::completedSettingKey(), &error);
    QVERIFY2(completed.has_value(), qPrintable(error));
    QCOMPARE(completed.value(), QStringLiteral("1"));
}

/**
 * @brief 仅写过安全开关键的升级用户同样视为已使用过本应用。
 *
 * 无参数、无返回值。覆盖 vault_password_enabled 与 local_credential_key 两条路径。
 */
void FirstRunOnboardingTest::existingSecuritySettingsSkipAndMarkCompleted()
{
    QString error;
    QVERIFY2(m_database->setSetting(QStringLiteral("security/vault_password_enabled"),
                                    QStringLiteral("0"),
                                    &error),
             qPrintable(error));
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, false, false, false));

    ApplicationDatabase second(ApplicationDatabase::inMemoryPath());
    QVERIFY2(second.initialize(&error), qPrintable(error));
    QVERIFY2(second.setSetting(QStringLiteral("security/local_credential_key"),
                               QStringLiteral("present"),
                               &error),
             qPrintable(error));
    QVERIFY(!FirstRunOnboarding::shouldPresent(&second, false, false, false));
}

/**
 * @brief 预览、SecureCRT 和测试进程都不得弹窗。
 *
 * 无参数、无返回值。这些路径也不应写入完成标记，以免污染真实首次启动状态。
 */
void FirstRunOnboardingTest::excludedLaunchModesDoNotPresent()
{
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, true, false, false));
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, false, true, false));
    QVERIFY(!FirstRunOnboarding::shouldPresent(m_database, false, false, true));
}

QTEST_MAIN(FirstRunOnboardingTest)
#include "FirstRunOnboardingTest.moc"
