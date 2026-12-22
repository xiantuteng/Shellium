#include "terminal/LocalShellProfile.h"

#include <QDir>
#include <QHash>
#include <QSet>
#include <QTest>

/**
 * @brief 覆盖本地终端档案的探测、回退、WSL 解码和 Windows 命令行引用。
 *
 * 用例通过注入文件系统与 PATH 回调，在非 Windows 机器上也能验证八种 Windows 终端的
 * 启动参数。不启动真实 Shell，因此不会依赖本机是否安装 Git、Cmder 或 WSL。
 */
class LocalShellProfileTest final : public QObject {
    Q_OBJECT

private slots:
    /** @brief 带空格路径必须被引用，否则 CreateProcess 会把 Program Files 拆开。 */
    void quotesWindowsArgumentsWithSpaces();
    /** @brief cmd.exe 命令行必须用 CMD 引用，不能把环境变量载荷按 CRT 规则拆开。 */
    void quotesCmdPayloadForCmderLaunch();
    /** @brief UTF-16LE 的 wsl -l -q 输出应还原为发行版名称。 */
    void decodesUtf16WslDistributionList();
    /** @brief UTF-8 回退路径同样能解析发行版，并丢掉帮助提示。 */
    void decodesUtf8WslDistributionListAndDropsHelpText();
    /** @brief 伪造的 Windows 安装树应识别全部八种终端，且不收录 GUI 包装器。 */
    void detectsWindowsShellsFromInstallPaths();
    /**
     * @brief defaultOptions 之后关闭 WSL 进程查询必须生效。
     *
     * 旧实现会在 defaultOptions() 里把 allowWslProcessQuery=true 捕进回调，设置页再改
     * false 也无法阻止主线程等待 wsl.exe。
     */
    void detectHonorsDisabledWslProcessQueryAfterDefaultOptions();
    /**
     * @brief Cmder 安装路径含空格、&、%、! 时，真实路径只能出现在环境变量里。
     *
     * 命令行若直接拼接这些字符，cmd.exe 会拆命令、展开变量或做延迟扩展。
     */
    void cmderLaunchKeepsSpecialPathOutOfCmdLine();
    /** @brief 首选档案卸载后应回退到下一可用项。 */
    void resolveDefaultFallsBackWhenPreferredMissing();
    /** @brief POSIX 探测至少返回登录 Shell。 */
    void detectsPosixLoginShell();
};

/**
 * @brief 带空格路径必须被 CRT 规则引用。
 *
 * 无参数、无返回值。
 */
void LocalShellProfileTest::quotesWindowsArgumentsWithSpaces()
{
    QCOMPARE(LocalShellCatalog::quoteWindowsArgument(QStringLiteral("cmd.exe")),
             QStringLiteral("cmd.exe"));
    QCOMPARE(LocalShellCatalog::quoteWindowsArgument(
                 QStringLiteral("C:\\Program Files\\Git\\bin\\bash.exe")),
             QStringLiteral("\"C:\\Program Files\\Git\\bin\\bash.exe\""));
    QCOMPARE(LocalShellCatalog::windowsCommandLine(
                 QStringLiteral("C:/Program Files/Git/bin/bash.exe"),
                 {QStringLiteral("--login"), QStringLiteral("-i")}),
             QStringLiteral("\"C:\\Program Files\\Git\\bin\\bash.exe\" --login -i"));
}

/**
 * @brief 锁定 cmd.exe 的命令行拼装结果。
 *
 * 无参数、无返回值；断言失败由 QtTest 报告。本用例不启动真实 cmd，只检查字符串规则。
 */
void LocalShellProfileTest::quotesCmdPayloadForCmderLaunch()
{
    QCOMPARE(LocalShellCatalog::quoteCmdArgument(QStringLiteral("plain")),
             QStringLiteral("\"plain\""));
    QCOMPARE(LocalShellCatalog::quoteCmdArgument(QStringLiteral("Ann & Bob")),
             QStringLiteral("\"Ann & Bob\""));
    QCOMPARE(LocalShellCatalog::windowsCmdCommandLine(
                 QStringLiteral("C:/Windows/System32/cmd.exe"),
                 {QStringLiteral("/d"),
                  QStringLiteral("/v:off"),
                  QStringLiteral("/s"),
                  QStringLiteral("/k"),
                  QStringLiteral("%SHELLIUM_CMDER_INIT%")}),
             QStringLiteral(
                 "C:\\Windows\\System32\\cmd.exe /d /v:off /s /k \"\"%SHELLIUM_CMDER_INIT%\"\""));
}

/**
 * @brief UTF-16LE 的 wsl -l -q 输出应还原为发行版名称。
 *
 * 无参数、无返回值。
 */
void LocalShellProfileTest::decodesUtf16WslDistributionList()
{
    const QString source = QStringLiteral("Ubuntu\r\nDebian\r\n");
    QByteArray raw;
    raw.append(char(0xFF));
    raw.append(char(0xFE));
    const ushort *utf16 = source.utf16();
    raw.append(reinterpret_cast<const char *>(utf16), source.size() * 2);
    QCOMPARE(LocalShellCatalog::decodeWslDistributionList(raw),
             (QStringList{QStringLiteral("Ubuntu"), QStringLiteral("Debian")}));
}

/**
 * @brief UTF-8 回退路径同样能解析发行版，并丢掉帮助提示。
 *
 * 无参数、无返回值。
 */
void LocalShellProfileTest::decodesUtf8WslDistributionListAndDropsHelpText()
{
    const QByteArray raw = QByteArrayLiteral(
        "Windows Subsystem for Linux Distributions:\nUbuntu-22.04\n\nDebian\n");
    QCOMPARE(LocalShellCatalog::decodeWslDistributionList(raw),
             (QStringList{QStringLiteral("Ubuntu-22.04"), QStringLiteral("Debian")}));
}

/**
 * @brief 伪造的 Windows 安装树应识别全部八种终端，且不收录 GUI 包装器。
 *
 * 无参数、无返回值。注入文件系统与环境变量，不依赖本机真实安装。
 */
void LocalShellProfileTest::detectsWindowsShellsFromInstallPaths()
{
    QSet<QString> existing = {
        QStringLiteral("C:/Program Files/PowerShell/7/pwsh.exe"),
        QStringLiteral("C:/Windows/System32/WindowsPowerShell/v1.0/powershell.exe"),
        QStringLiteral("C:/Windows/System32/wsl.exe"),
        QStringLiteral("C:/Program Files/Git/bin/bash.exe"),
        QStringLiteral("C:/Program Files/Git/git-bash.exe"),
        QStringLiteral("C:/cygwin64/bin/bash.exe"),
        QStringLiteral("C:/msys64/usr/bin/bash.exe"),
        QStringLiteral("C:/Users/Ann/cmder/vendor/init.bat"),
        QStringLiteral("C:/Users/Ann/cmder/Cmder.exe"),
        QStringLiteral("C:/Windows/System32/cmd.exe"),
    };

    LocalShellDetectOptions options;
    options.windowsPlatform = true;
    options.allowWslProcessQuery = false;
    options.pathExists = [&existing](const QString &path) {
        return existing.contains(QDir::fromNativeSeparators(path));
    };
    options.isExecutable = options.pathExists;
    options.findOnPath = [](const QString &) { return QString(); };
    options.environmentValue = [](const QString &name) {
        if (name == QLatin1String("ProgramFiles")) {
            return QStringLiteral("C:/Program Files");
        }
        if (name == QLatin1String("SystemRoot")) {
            return QStringLiteral("C:/Windows");
        }
        if (name == QLatin1String("USERPROFILE")) {
            return QStringLiteral("C:/Users/Ann");
        }
        if (name == QLatin1String("ComSpec")) {
            return QStringLiteral("C:/Windows/System32/cmd.exe");
        }
        return QString();
    };
    options.listWslDistributions = []() { return QStringList{QStringLiteral("Ubuntu")}; };

    const QList<LocalShellProfile> profiles = LocalShellCatalog::detect(options);
    QHash<QString, LocalShellProfile> byId;
    for (const LocalShellProfile &profile : profiles) {
        byId.insert(profile.id, profile);
        QVERIFY2(!profile.program.contains(QLatin1String("git-bash.exe"), Qt::CaseInsensitive),
                 "Git Bash 不得启动 git-bash.exe GUI 包装器");
        QVERIFY2(!profile.program.contains(QLatin1String("Cmder.exe"), Qt::CaseInsensitive),
                 "Cmder 不得启动 Cmder.exe GUI 包装器");
    }

    QVERIFY(byId.contains(QStringLiteral("pwsh")));
    QVERIFY(byId.contains(QStringLiteral("windows-powershell")));
    QVERIFY(byId.contains(QStringLiteral("wsl:Ubuntu")));
    QVERIFY(byId.contains(QStringLiteral("git-bash")));
    QVERIFY(byId.contains(QStringLiteral("cygwin")));
    QVERIFY(byId.contains(QStringLiteral("msys2")));
    QVERIFY(byId.contains(QStringLiteral("cmder")));
    QVERIFY(byId.contains(QStringLiteral("cmd")));

    QCOMPARE(byId.value(QStringLiteral("git-bash")).arguments,
             (QStringList{QStringLiteral("--login"), QStringLiteral("-i")}));
    QCOMPARE(byId.value(QStringLiteral("cygwin")).arguments,
             (QStringList{QStringLiteral("--login"), QStringLiteral("-i")}));
    QCOMPARE(byId.value(QStringLiteral("msys2")).arguments,
             (QStringList{QStringLiteral("--login"), QStringLiteral("-i")}));
    QCOMPARE(byId.value(QStringLiteral("git-bash")).environment.value(QStringLiteral("MSYSTEM")),
             QStringLiteral("MINGW64"));
    QCOMPARE(byId.value(QStringLiteral("msys2")).environment.value(QStringLiteral("MSYSTEM")),
             QStringLiteral("MSYS"));
    QCOMPARE(byId.value(QStringLiteral("cmder")).arguments,
             (QStringList{QStringLiteral("/d"),
                          QStringLiteral("/v:off"),
                          QStringLiteral("/s"),
                          QStringLiteral("/k"),
                          QStringLiteral("%SHELLIUM_CMDER_INIT%")}));
    QVERIFY(byId.value(QStringLiteral("cmder"))
                .environment.value(LocalShellCatalog::cmderInitEnvironmentKey())
                .contains(QLatin1String("vendor\\init.bat"))
            || byId.value(QStringLiteral("cmder"))
                   .environment.value(LocalShellCatalog::cmderInitEnvironmentKey())
                   .contains(QLatin1String("vendor/init.bat")));
    const QString cmderCommand = LocalShellCatalog::windowsCmdCommandLine(
        byId.value(QStringLiteral("cmder")).program,
        byId.value(QStringLiteral("cmder")).arguments);
    QVERIFY(!cmderCommand.contains(QLatin1String("init.bat")));
    QVERIFY(cmderCommand.contains(QLatin1String("%SHELLIUM_CMDER_INIT%")));
    QCOMPARE(byId.value(QStringLiteral("wsl:Ubuntu")).arguments,
             (QStringList{QStringLiteral("-d"), QStringLiteral("Ubuntu")}));
}

/**
 * @brief 验证设置页“先取默认选项、再关闭 WSL 进程查询”的调用顺序。
 *
 * 无参数、无返回值。通过注入 queryWslDistributions 观察 detect 实际采用的开关；
 * 非 Windows 机器不会启动 wsl.exe，因此这是唯一能锁住该缺陷的观察点。
 */
void LocalShellProfileTest::detectHonorsDisabledWslProcessQueryAfterDefaultOptions()
{
    QVERIFY2(!LocalShellCatalog::defaultOptions().listWslDistributions,
             "defaultOptions 不得提前绑定 WSL 回调，否则后续关闭查询无效");

    int observedAllow = -1;
    int queryCount = 0;
    LocalShellDetectOptions options = LocalShellCatalog::defaultOptions();
    options.windowsPlatform = true;
    options.allowWslProcessQuery = false;
    options.pathExists = [](const QString &path) {
        const QString native = QDir::fromNativeSeparators(path);
        return native == QLatin1String("C:/Windows/System32/wsl.exe")
            || native == QLatin1String("C:/Windows/System32/cmd.exe");
    };
    options.isExecutable = options.pathExists;
    options.findOnPath = [](const QString &) { return QString(); };
    options.environmentValue = [](const QString &name) {
        if (name == QLatin1String("SystemRoot")) {
            return QStringLiteral("C:/Windows");
        }
        if (name == QLatin1String("ComSpec")) {
            return QStringLiteral("C:/Windows/System32/cmd.exe");
        }
        return QString();
    };
    options.queryWslDistributions = [&observedAllow, &queryCount](const bool allowProcessQuery) {
        observedAllow = allowProcessQuery ? 1 : 0;
        ++queryCount;
        return QStringList();
    };

    const QList<LocalShellProfile> profiles = LocalShellCatalog::detect(options);
    QCOMPARE(queryCount, 1);
    QCOMPARE(observedAllow, 0);
    QVERIFY(LocalShellCatalog::findById(profiles, QStringLiteral("cmd")).isValid()
            || LocalShellCatalog::findById(profiles, QStringLiteral("wsl")).isValid());
}

/**
 * @brief 用含特殊字符的 Cmder 根目录验证路径不会进入 cmd 命令行。
 * @param cmderRoot 伪造的安装根目录，内部需能拼出 vendor/init.bat。
 *
 * 无返回值。失败时由调用方的 QVERIFY 报告。
 */
void assertCmderSpecialPath(const QString &cmderRoot)
{
    const QString initPath = QDir(cmderRoot).filePath(QStringLiteral("vendor/init.bat"));
    QSet<QString> existing = {QDir::fromNativeSeparators(initPath),
                              QStringLiteral("C:/Windows/System32/cmd.exe")};

    LocalShellDetectOptions options;
    options.windowsPlatform = true;
    options.allowWslProcessQuery = false;
    options.pathExists = [&existing](const QString &path) {
        return existing.contains(QDir::fromNativeSeparators(path));
    };
    options.isExecutable = options.pathExists;
    options.findOnPath = [](const QString &) { return QString(); };
    options.environmentValue = [cmderRoot](const QString &name) {
        if (name == QLatin1String("CMDER_ROOT")) {
            return cmderRoot;
        }
        if (name == QLatin1String("SystemRoot")) {
            return QStringLiteral("C:/Windows");
        }
        if (name == QLatin1String("ComSpec")) {
            return QStringLiteral("C:/Windows/System32/cmd.exe");
        }
        return QString();
    };
    options.listWslDistributions = []() { return QStringList(); };

    const LocalShellProfile cmder =
        LocalShellCatalog::findById(LocalShellCatalog::detect(options), QStringLiteral("cmder"));
    QVERIFY2(cmder.isValid(), qPrintable(cmderRoot));
    const QString stored = cmder.environment.value(LocalShellCatalog::cmderInitEnvironmentKey());
    QVERIFY2(stored.contains(QLatin1String("init.bat")), qPrintable(stored));
    // 特殊字符必须原样留在环境变量中，证明探测没有把路径丢掉或提前展开。
    if (cmderRoot.contains(QLatin1Char(' '))) {
        QVERIFY2(stored.contains(QLatin1Char(' ')), qPrintable(stored));
    }
    if (cmderRoot.contains(QLatin1Char('&'))) {
        QVERIFY2(stored.contains(QLatin1Char('&')), qPrintable(stored));
    }
    if (cmderRoot.contains(QLatin1Char('%'))) {
        QVERIFY2(stored.contains(QLatin1Char('%')), qPrintable(stored));
    }
    if (cmderRoot.contains(QLatin1Char('!'))) {
        QVERIFY2(stored.contains(QLatin1Char('!')), qPrintable(stored));
    }

    const QString commandLine =
        LocalShellCatalog::windowsCmdCommandLine(cmder.program, cmder.arguments);
    QVERIFY2(!commandLine.contains(QLatin1String("init.bat")), qPrintable(commandLine));
    QVERIFY2(!commandLine.contains(QLatin1Char('&')), qPrintable(commandLine));
    QVERIFY2(!commandLine.contains(QLatin1String("%TEMP%")), qPrintable(commandLine));
    QVERIFY2(commandLine.contains(QLatin1String("/v:off")), qPrintable(commandLine));
    QVERIFY(commandLine.contains(QLatin1String("%SHELLIUM_CMDER_INIT%")));
}

/**
 * @brief 覆盖 Cmder 路径中的空格、&、% 和 !。
 *
 * 无参数、无返回值。每种路径单独探测，避免一个失败掩盖其余字符类别。
 */
void LocalShellProfileTest::cmderLaunchKeepsSpecialPathOutOfCmdLine()
{
    assertCmderSpecialPath(QStringLiteral("C:/Users/Ann Smith/cmder"));
    assertCmderSpecialPath(QStringLiteral("C:/Users/Ann & Bob/cmder"));
    assertCmderSpecialPath(QStringLiteral("C:/Users/Ann%TEMP%/cmder"));
    assertCmderSpecialPath(QStringLiteral("C:/Users/Ann!/cmder"));
}

/**
 * @brief 首选档案卸载后应回退到下一可用项。
 *
 * 无参数、无返回值。
 */
void LocalShellProfileTest::resolveDefaultFallsBackWhenPreferredMissing()
{
    LocalShellProfile cmd;
    cmd.id = QStringLiteral("cmd");
    cmd.displayName = QStringLiteral("Command Prompt");
    cmd.program = QStringLiteral("C:/Windows/System32/cmd.exe");
    LocalShellProfile pwsh;
    pwsh.id = QStringLiteral("pwsh");
    pwsh.displayName = QStringLiteral("PowerShell");
    pwsh.program = QStringLiteral("C:/Program Files/PowerShell/7/pwsh.exe");

    const LocalShellProfile kept =
        LocalShellCatalog::resolveDefault({pwsh, cmd}, QStringLiteral("cmd"));
    QCOMPARE(kept.id, QStringLiteral("cmd"));

    const LocalShellProfile fallback =
        LocalShellCatalog::resolveDefault({pwsh, cmd}, QStringLiteral("git-bash"));
    QVERIFY(fallback.isValid());
    QVERIFY(fallback.id != QLatin1String("git-bash"));
}

/**
 * @brief POSIX 探测至少返回登录 Shell。
 *
 * 无参数、无返回值。注入 SHELL 与可执行位，不依赖测试机真实登录环境。
 */
void LocalShellProfileTest::detectsPosixLoginShell()
{
    LocalShellDetectOptions options;
    options.windowsPlatform = false;
    options.environmentValue = [](const QString &name) {
        return name == QLatin1String("SHELL") ? QStringLiteral("/bin/zsh") : QString();
    };
    options.pathExists = [](const QString &path) {
        return path == QLatin1String("/bin/zsh") || path == QLatin1String("/bin/bash")
            || path == QLatin1String("/bin/sh");
    };
    options.isExecutable = options.pathExists;
    options.findOnPath = [](const QString &) { return QString(); };
    options.listWslDistributions = []() { return QStringList(); };

    const QList<LocalShellProfile> profiles = LocalShellCatalog::detect(options);
    QVERIFY(!profiles.isEmpty());
    QCOMPARE(profiles.constFirst().id, QStringLiteral("posix-login"));
    QCOMPARE(profiles.constFirst().program, QStringLiteral("/bin/zsh"));
    QCOMPARE(profiles.constFirst().arguments, (QStringList{QStringLiteral("-l")}));
}

QTEST_MAIN(LocalShellProfileTest)
#include "LocalShellProfileTest.moc"
