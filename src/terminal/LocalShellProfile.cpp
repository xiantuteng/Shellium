#include "terminal/LocalShellProfile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#if defined(Q_OS_WIN)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace {

/** @brief WSL 列表查询的最长等待时间；超时后改走注册表，避免欢迎页一直转圈。 */
constexpr int kWslQueryTimeoutMs = 2500;

/**
 * @brief 把缺省回调补成真实系统实现。
 * @param options 调用方传入的选项，可能只填了部分回调。
 * @return 文件系统、PATH 和环境变量回调都可安全调用的副本。WSL 枚举回调保持原样，
 *         由 detect() 按最终选项决定是否补上默认实现。
 */
LocalShellDetectOptions normalizedOptions(LocalShellDetectOptions options)
{
    if (!options.pathExists) {
        options.pathExists = [](const QString &path) { return QFileInfo::exists(path); };
    }
    if (!options.isExecutable) {
        options.isExecutable = [](const QString &path) {
            const QFileInfo info(path);
            return info.isFile() && info.isExecutable();
        };
    }
    if (!options.findOnPath) {
        options.findOnPath = [](const QString &executableName) {
            return QStandardPaths::findExecutable(executableName);
        };
    }
    if (!options.environmentValue) {
        options.environmentValue = [](const QString &name) {
            return qEnvironmentVariable(name.toUtf8().constData());
        };
    }
    // listWslDistributions 不在这里补空实现。空回调必须留给 detect() 按最终的
    // allowWslProcessQuery 构造，否则设置页先 defaultOptions() 再把查询关掉会完全无效。
    return options;
}

/**
 * @brief 把探测到的路径整理成可写入档案的稳定形式。
 * @param path 候选路径，测试里可能是 “C:/...” 这种非本机绝对路径。
 * @return 规范化后的路径；空输入返回空串。
 *
 * POSIX 上 QDir::isAbsolutePath("C:/...") 为 false，若走 QFileInfo::absoluteFilePath，
 * Qt 会把当前工作目录拼到前面，欢迎页和启动参数都会拿到错误位置。Windows 盘符路径因此
 * 原样保留，只统一分隔符。
 */
QString stableDetectedPath(const QString &path)
{
    const QString native = QDir::fromNativeSeparators(path.trimmed());
    if (native.isEmpty()) {
        return {};
    }
    const bool windowsAbsolute = native.size() >= 3 && native.at(0).isLetter()
        && native.at(1) == QLatin1Char(':')
        && (native.at(2) == QLatin1Char('/') || native.at(2) == QLatin1Char('\\'));
    if (windowsAbsolute) {
        return native;
    }
    if (QDir::isAbsolutePath(native)) {
        return QFileInfo(native).absoluteFilePath();
    }
    return native;
}

/**
 * @brief 把路径改成 Windows 反斜杠形式，供 cmd 环境变量和命令行使用。
 * @param path Qt 风格或混用分隔符的路径。
 * @return 仅替换分隔符后的副本；不解析、不引用。
 */
QString toWindowsNativePath(QString path)
{
    path.replace(QLatin1Char('/'), QLatin1Char('\\'));
    return path;
}

/**
 * @brief 在候选路径中返回第一个存在且可执行的文件。
 * @param options 已补齐回调的探测选项。
 * @param candidates 按优先级排列的绝对路径。
 * @return 命中的路径；全部不可用时返回空串。
 */
QString firstExistingExecutable(const LocalShellDetectOptions &options,
                                const QStringList &candidates)
{
    for (const QString &candidate : candidates) {
        if (candidate.trimmed().isEmpty()) {
            continue;
        }
        const QString native = QDir::fromNativeSeparators(candidate);
        if (options.isExecutable(native) || options.isExecutable(candidate)) {
            // 测试会在 POSIX 上注入 “C:/...” 这种非本机绝对路径；若走 absoluteFilePath，
            // Qt 会把当前工作目录拼到前面，欢迎页和启动参数都会拿到错误的程序位置。
            if (QDir::isAbsolutePath(native)) {
                return QFileInfo(native).absoluteFilePath();
            }
            return native;
        }
    }
    return {};
}

/**
 * @brief 拼接目录与相对路径，统一使用 Qt 分隔符便于跨平台测试。
 * @param root 根目录。
 * @param relative 相对片段。
 * @return 拼接后的路径；root 为空时返回空串，避免把相对路径误判成系统目录。
 */
QString joinPath(const QString &root, const QString &relative)
{
    if (root.trimmed().isEmpty()) {
        return {};
    }
    return QDir(root).filePath(relative);
}

/**
 * @brief 从 PATH 上的 git.exe 反推同套件的 bash.exe。
 * @param gitExecutable findOnPath("git.exe") 的结果。
 * @return 候选 bash 路径列表；git 路径为空时返回空列表。
 *
 * Git for Windows 常把 git.exe 放在 Git/cmd，真正用于 ConPTY 的是 Git/bin/bash.exe。
 * 不能直接把 PATH 里的 bash.exe 当成 Git Bash，因为 Cygwin 和 MSYS2 也会提供同名程序。
 */
QStringList gitBashCandidatesFromGit(const QString &gitExecutable)
{
    if (gitExecutable.trimmed().isEmpty()) {
        return {};
    }
    const QDir gitDir = QFileInfo(gitExecutable).absoluteDir();
    return {gitDir.filePath(QStringLiteral("bash.exe")),
            QDir(gitDir.filePath(QStringLiteral(".."))).filePath(QStringLiteral("bin/bash.exe")),
            QDir(gitDir.filePath(QStringLiteral("../.."))).filePath(QStringLiteral("bin/bash.exe"))};
}

/**
 * @brief 若档案有效且 id 尚未出现，则追加到结果。
 * @param profiles 正在累积的结果列表。
 * @param seen 已收录的稳定 id。
 * @param profile 待追加档案。
 */
void appendUnique(QList<LocalShellProfile> *profiles,
                  QSet<QString> *seen,
                  const LocalShellProfile &profile)
{
    if (profiles == nullptr || seen == nullptr || !profile.isValid()) {
        return;
    }
    if (seen->contains(profile.id)) {
        return;
    }
    seen->insert(profile.id);
    profiles->append(profile);
}

#if defined(Q_OS_WIN)
/**
 * @brief 从 HKCU Lxss 注册表读取已安装发行版，作为 wsl.exe 超时后的回退。
 * @return 发行版 DistributionName 列表；注册表不可读时返回空列表。
 *
 * 只读当前用户配置，不提升权限。键不存在表示从未安装 WSL，属于正常空结果。
 */
QStringList wslDistributionsFromRegistry()
{
    QStringList names;
    HKEY lxssKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Lxss",
                      0,
                      KEY_READ,
                      &lxssKey)
        != ERROR_SUCCESS) {
        return names;
    }

    DWORD index = 0;
    wchar_t subKeyName[256];
    DWORD subKeyLength = 256;
    while (RegEnumKeyExW(lxssKey,
                         index,
                         subKeyName,
                         &subKeyLength,
                         nullptr,
                         nullptr,
                         nullptr,
                         nullptr)
           == ERROR_SUCCESS) {
        HKEY distroKey = nullptr;
        if (RegOpenKeyExW(lxssKey, subKeyName, 0, KEY_READ, &distroKey) == ERROR_SUCCESS) {
            wchar_t valueBuffer[256];
            DWORD valueBytes = sizeof(valueBuffer);
            DWORD valueType = 0;
            if (RegQueryValueExW(distroKey,
                                 L"DistributionName",
                                 nullptr,
                                 &valueType,
                                 reinterpret_cast<LPBYTE>(valueBuffer),
                                 &valueBytes)
                    == ERROR_SUCCESS
                && (valueType == REG_SZ || valueType == REG_EXPAND_SZ)) {
                const QString name = QString::fromWCharArray(valueBuffer).trimmed();
                if (!name.isEmpty() && !names.contains(name)) {
                    names.append(name);
                }
            }
            RegCloseKey(distroKey);
        }
        ++index;
        subKeyLength = 256;
    }
    RegCloseKey(lxssKey);
    return names;
}

/**
 * @brief 带超时运行 `wsl.exe -l -q` 并解码发行版列表。
 * @return 发行版名称；超时、非零退出或解码失败时返回空列表。
 *
 * 必须在后台线程调用：waitForFinished 会阻塞当前线程。超时后 kill 子进程，防止
 * WSL 服务卡住时留下孤儿 wsl.exe。
 */
QStringList queryWslDistributionsFromProcess()
{
    const QString wslPath = QStandardPaths::findExecutable(QStringLiteral("wsl.exe"));
    if (wslPath.isEmpty()) {
        return {};
    }

    QProcess process;
    process.setProgram(wslPath);
    process.setArguments({QStringLiteral("-l"), QStringLiteral("-q")});
    process.start();
    if (!process.waitForStarted(kWslQueryTimeoutMs)) {
        process.kill();
        process.waitForFinished(500);
        return {};
    }
    if (!process.waitForFinished(kWslQueryTimeoutMs)) {
        process.kill();
        process.waitForFinished(500);
        return {};
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        return {};
    }
    return LocalShellCatalog::decodeWslDistributionList(process.readAllStandardOutput());
}
#endif

/**
 * @brief 生产环境的 WSL 发行版枚举：先问 wsl.exe，失败再读注册表。
 * @return 发行版名称列表。
 */
QStringList defaultListWslDistributions(const bool allowProcessQuery)
{
#if defined(Q_OS_WIN)
    if (allowProcessQuery) {
        const QStringList fromProcess = queryWslDistributionsFromProcess();
        if (!fromProcess.isEmpty()) {
            return fromProcess;
        }
    }
    return wslDistributionsFromRegistry();
#else
    Q_UNUSED(allowProcessQuery)
    return {};
#endif
}

/**
 * @brief 探测 Windows 上的常见本地终端。
 * @param options 已补齐回调的选项。
 * @return 可用档案列表。
 *
 * 只收录能在 ConPTY 里交互的控制台程序。git-bash.exe、Cmder.exe、mintty.exe 都是 GUI
 * 包装器，启动后会脱离本应用窗口，因此明确排除。
 */
QList<LocalShellProfile> detectWindowsProfiles(const LocalShellDetectOptions &options)
{
    QList<LocalShellProfile> profiles;
    QSet<QString> seen;

    const QString programFiles = options.environmentValue(QStringLiteral("ProgramFiles"));
    const QString programFilesX86 = options.environmentValue(QStringLiteral("ProgramFiles(x86)"));
    const QString localAppData = options.environmentValue(QStringLiteral("LOCALAPPDATA"));
    const QString systemRoot = options.environmentValue(QStringLiteral("SystemRoot"));
    const QString userProfile = options.environmentValue(QStringLiteral("USERPROFILE"));
    const QString cmderRoot = options.environmentValue(QStringLiteral("CMDER_ROOT"));
    const QString gitInstallRoot = options.environmentValue(QStringLiteral("GIT_INSTALL_ROOT"));
    const QString cygwinRoot = options.environmentValue(QStringLiteral("CYGWIN_ROOT"));
    const QString msys2Root = options.environmentValue(QStringLiteral("MSYS2_ROOT"));

    // PowerShell 7 可与系统自带的 Windows PowerShell 并存，两者都要单独列出。
    LocalShellProfile pwsh;
    pwsh.id = QStringLiteral("pwsh");
    pwsh.displayName = QStringLiteral("PowerShell");
    pwsh.program = firstExistingExecutable(
        options,
        {options.findOnPath(QStringLiteral("pwsh.exe")),
         joinPath(programFiles, QStringLiteral("PowerShell/7/pwsh.exe")),
         joinPath(programFiles, QStringLiteral("PowerShell/7-preview/pwsh.exe")),
         joinPath(localAppData, QStringLiteral("Microsoft/WindowsApps/pwsh.exe"))});
    pwsh.arguments = {QStringLiteral("-NoLogo")};
    appendUnique(&profiles, &seen, pwsh);

    LocalShellProfile windowsPowerShell;
    windowsPowerShell.id = QStringLiteral("windows-powershell");
    windowsPowerShell.displayName = QStringLiteral("Windows PowerShell");
    windowsPowerShell.program = firstExistingExecutable(
        options,
        {options.findOnPath(QStringLiteral("powershell.exe")),
         joinPath(systemRoot, QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"))});
    windowsPowerShell.arguments = {QStringLiteral("-NoLogo")};
    appendUnique(&profiles, &seen, windowsPowerShell);

    const QString wslProgram = firstExistingExecutable(
        options,
        {options.findOnPath(QStringLiteral("wsl.exe")),
         joinPath(systemRoot, QStringLiteral("System32/wsl.exe"))});
    if (!wslProgram.isEmpty()) {
        // detect() 保证回调已绑定；若调用方构造了残缺选项，空回调按“没有发行版”处理，
        // 避免对空 std::function 调用导致测试或未来入口直接崩溃。
        const QStringList distros = options.listWslDistributions
            ? options.listWslDistributions()
            : QStringList();
        for (const QString &distro : distros) {
            const QString trimmed = distro.trimmed();
            if (trimmed.isEmpty()) {
                continue;
            }
            LocalShellProfile wsl;
            // 发行版名可能含空格，id 仍保留原文；启动时作为独立参数传递，不拼进未经引用
            // 的命令行，避免 “Ubuntu 22.04” 被拆开。
            wsl.id = QStringLiteral("wsl:") + trimmed;
            wsl.displayName = QStringLiteral("WSL · ") + trimmed;
            wsl.program = wslProgram;
            wsl.arguments = {QStringLiteral("-d"), trimmed};
            appendUnique(&profiles, &seen, wsl);
        }
        if (distros.isEmpty()) {
            // 已安装 wsl.exe 但发行版列表暂时读不到时，仍提供默认发行版入口；真正没有
            // 发行版时启动失败会由 LocalShellWorker 报错，欢迎页不会假装探测成功。
            LocalShellProfile wslDefault;
            wslDefault.id = QStringLiteral("wsl");
            wslDefault.displayName = QStringLiteral("WSL");
            wslDefault.program = wslProgram;
            appendUnique(&profiles, &seen, wslDefault);
        }
    }

    LocalShellProfile gitBash;
    gitBash.id = QStringLiteral("git-bash");
    gitBash.displayName = QStringLiteral("Git Bash");
    QStringList gitBashCandidates = gitBashCandidatesFromGit(
        options.findOnPath(QStringLiteral("git.exe")));
    gitBashCandidates.append({joinPath(gitInstallRoot, QStringLiteral("bin/bash.exe")),
                              joinPath(programFiles, QStringLiteral("Git/bin/bash.exe")),
                              joinPath(programFilesX86, QStringLiteral("Git/bin/bash.exe")),
                              joinPath(localAppData, QStringLiteral("Programs/Git/bin/bash.exe")),
                              joinPath(userProfile, QStringLiteral("scoop/apps/git/current/bin/bash.exe"))});
    gitBash.program = firstExistingExecutable(options, gitBashCandidates);
    gitBash.arguments = {QStringLiteral("--login"), QStringLiteral("-i")};
    // Git Bash 的登录脚本依赖 MSYSTEM 选择 MinGW 前缀；不设时部分机器会落到残缺的 PATH。
    gitBash.environment.insert(QStringLiteral("MSYSTEM"), QStringLiteral("MINGW64"));
    appendUnique(&profiles, &seen, gitBash);

    LocalShellProfile cygwin;
    cygwin.id = QStringLiteral("cygwin");
    cygwin.displayName = QStringLiteral("Cygwin");
    cygwin.program = firstExistingExecutable(
        options,
        {joinPath(cygwinRoot, QStringLiteral("bin/bash.exe")),
         QStringLiteral("C:/cygwin64/bin/bash.exe"),
         QStringLiteral("C:/cygwin/bin/bash.exe"),
         joinPath(programFiles, QStringLiteral("Cygwin/bin/bash.exe"))});
    cygwin.arguments = {QStringLiteral("--login"), QStringLiteral("-i")};
    appendUnique(&profiles, &seen, cygwin);

    LocalShellProfile msys2;
    msys2.id = QStringLiteral("msys2");
    msys2.displayName = QStringLiteral("MSYS2");
    msys2.program = firstExistingExecutable(
        options,
        {joinPath(msys2Root, QStringLiteral("usr/bin/bash.exe")),
         QStringLiteral("C:/msys64/usr/bin/bash.exe"),
         joinPath(programFiles, QStringLiteral("msys64/usr/bin/bash.exe")),
         QStringLiteral("C:/msys32/usr/bin/bash.exe")});
    msys2.arguments = {QStringLiteral("--login"), QStringLiteral("-i")};
    // MSYSTEM 决定 MSYS2 启动哪一套前缀；缺省 MSYS 与官方 “MSYS2 MSYS” 快捷方式一致。
    msys2.environment.insert(QStringLiteral("MSYSTEM"), QStringLiteral("MSYS"));
    msys2.environment.insert(QStringLiteral("CHERE_INVOKING"), QStringLiteral("1"));
    appendUnique(&profiles, &seen, msys2);

    const QStringList cmderRoots = {cmderRoot,
                                    joinPath(userProfile, QStringLiteral("cmder")),
                                    QStringLiteral("C:/cmder"),
                                    joinPath(programFiles, QStringLiteral("cmder")),
                                    joinPath(localAppData, QStringLiteral("cmder"))};
    QString cmderInit;
    for (const QString &root : cmderRoots) {
        const QString candidate = joinPath(root, QStringLiteral("vendor/init.bat"));
        if (!candidate.isEmpty() && options.pathExists(candidate)) {
            // 不能用 QFileInfo::absoluteFilePath：POSIX 测试机会把 C:/... 当成相对路径。
            cmderInit = stableDetectedPath(candidate);
            break;
        }
    }
    if (!cmderInit.isEmpty()) {
        LocalShellProfile cmder;
        cmder.id = QStringLiteral("cmder");
        cmder.displayName = QStringLiteral("Cmder");
        cmder.program = firstExistingExecutable(
            options,
            {options.findOnPath(QStringLiteral("cmd.exe")),
             joinPath(systemRoot, QStringLiteral("System32/cmd.exe")),
             QStringLiteral("cmd.exe")});
        if (cmder.program.isEmpty()) {
            cmder.program = QStringLiteral("cmd.exe");
        }
        // cmd.exe 会再次解析 /k 之后的文本：空格、&、%、! 都不能靠 CRT 引用兜住。
        // 把 init.bat 的真实路径放进环境变量，命令行只保留固定的双层引号命令，由
        // CreateProcess 的 Unicode 环境块传递路径，避免 CALL 二次展开路径中的百分号。
        // /d 跳过 AutoRun，避免用户自定义启动脚本污染内嵌会话；/v:off 关闭延迟扩展，
        // 路径里的 ! 才不会被当成变量。/k 让 init.bat 跑完后留下交互提示符。
        cmder.environment.insert(LocalShellCatalog::cmderInitEnvironmentKey(),
                                 toWindowsNativePath(cmderInit));
        cmder.arguments = {QStringLiteral("/d"),
                           QStringLiteral("/v:off"),
                           QStringLiteral("/s"),
                           QStringLiteral("/k"),
                           QLatin1Char('%') + LocalShellCatalog::cmderInitEnvironmentKey()
                               + QLatin1Char('%')};
        appendUnique(&profiles, &seen, cmder);
    }

    LocalShellProfile cmd;
    cmd.id = QStringLiteral("cmd");
    cmd.displayName = QStringLiteral("Command Prompt");
    cmd.program = firstExistingExecutable(
        options,
        {options.environmentValue(QStringLiteral("ComSpec")),
         options.findOnPath(QStringLiteral("cmd.exe")),
         joinPath(systemRoot, QStringLiteral("System32/cmd.exe"))});
    if (cmd.program.isEmpty()) {
        cmd.program = QStringLiteral("cmd.exe");
    }
    appendUnique(&profiles, &seen, cmd);

    return profiles;
}

/**
 * @brief 探测 POSIX 登录 Shell 以及常见的其他交互 Shell。
 * @param options 已补齐回调的选项。
 * @return 可用档案列表；登录 Shell 始终排在第一项。
 *
 * 保留原有“启动用户登录 Shell”的行为，同时把本机还能找到的 bash/zsh/fish 列出来，
 * 让欢迎页在 macOS/Linux 上同样有可选项。不改变 LocalShellWorker 默认的 -l 登录语义。
 */
QList<LocalShellProfile> detectPosixProfiles(const LocalShellDetectOptions &options)
{
    QList<LocalShellProfile> profiles;
    QSet<QString> seen;

    const QString environmentShell = options.environmentValue(QStringLiteral("SHELL"));
    QString loginShell;
    if (options.pathExists(QStringLiteral("/.flatpak-info"))) {
        loginShell = QDir::isAbsolutePath(environmentShell) ? environmentShell
                                                            : QStringLiteral("/bin/bash");
    } else {
        const auto usable = [&options](const QString &path) {
            if (!QDir::isAbsolutePath(path) || !options.isExecutable(path)) {
                return false;
            }
            const QString name = QFileInfo(path).fileName();
            return name != QLatin1String("nologin") && name != QLatin1String("false");
        };
        for (const QString &candidate : {environmentShell,
                                         QStringLiteral("/bin/bash"),
                                         QStringLiteral("/usr/bin/bash"),
                                         QStringLiteral("/bin/zsh"),
                                         QStringLiteral("/bin/sh")}) {
            if (usable(candidate)) {
                loginShell = candidate;
                break;
            }
        }
        if (loginShell.isEmpty()) {
            loginShell = QStringLiteral("/bin/sh");
        }
    }

    LocalShellProfile login;
    login.id = QStringLiteral("posix-login");
    login.displayName = QFileInfo(loginShell).fileName();
    if (login.displayName.isEmpty()) {
        login.displayName = QStringLiteral("Login shell");
    }
    login.program = loginShell;
    login.arguments = {QStringLiteral("-l")};
    appendUnique(&profiles, &seen, login);

    const QStringList extraShells = {QStringLiteral("/bin/zsh"),
                                     QStringLiteral("/bin/bash"),
                                     QStringLiteral("/usr/bin/bash"),
                                     QStringLiteral("/usr/bin/zsh"),
                                     QStringLiteral("/usr/bin/fish"),
                                     QStringLiteral("/opt/homebrew/bin/bash"),
                                     QStringLiteral("/opt/homebrew/bin/fish"),
                                     QStringLiteral("/usr/local/bin/bash"),
                                     QStringLiteral("/usr/local/bin/fish")};
    for (const QString &path : extraShells) {
        if (!options.isExecutable(path)) {
            continue;
        }
        if (QFileInfo(path).canonicalFilePath() == QFileInfo(loginShell).canonicalFilePath()) {
            continue;
        }
        LocalShellProfile extra;
        extra.id = QStringLiteral("posix:") + path;
        extra.displayName = QFileInfo(path).fileName();
        extra.program = path;
        extra.arguments = {QStringLiteral("-l")};
        appendUnique(&profiles, &seen, extra);
    }
    return profiles;
}

} // namespace

/**
 * @brief 枚举已安装的 WSL 发行版。
 * @param allowProcessQuery true 时先跑带超时的 wsl.exe，失败再读注册表；false 时只读注册表。
 * @return 发行版名称；非 Windows 或查询失败时返回空列表。
 *
 * 本函数可能阻塞调用线程直至超时，GUI 路径必须传 false。
 */
QStringList LocalShellCatalog::installedWslDistributions(const bool allowProcessQuery)
{
    return defaultListWslDistributions(allowProcessQuery);
}

/**
 * @brief 返回填好真实文件系统后端、但尚未绑定 WSL 枚举回调的默认选项。
 * @return 可供 detect() 继续按最终 allowWslProcessQuery 补全的选项。
 */
LocalShellDetectOptions LocalShellCatalog::defaultOptions()
{
    // 只补文件系统与 PATH 回调。WSL 枚举依赖调用方稍后可能改写的 allowWslProcessQuery，
    // 必须等 detect() 看到最终选项后再绑定，否则设置页和新建标签把查询关掉也不会生效。
    return normalizedOptions({});
}

/**
 * @brief 探测当前机器上可启动的本地终端。
 * @param options 查找后端；缺省回调补成系统实现。WSL 枚举按最终 allowWslProcessQuery 绑定。
 * @return 按展示顺序排列的可用档案。
 *
 * 可能访问磁盘并在允许时等待 wsl.exe，欢迎页必须放到后台线程。单项失败会被跳过。
 */
QList<LocalShellProfile> LocalShellCatalog::detect(LocalShellDetectOptions options)
{
    // 必须在 normalizedOptions 之前记下调用方是否注入了完整列表回调，避免把“空回调”
    // 和“测试直接返回固定发行版”混为一谈。
    const bool hasCustomWslLister = static_cast<bool>(options.listWslDistributions);
    const auto customWslLister = options.listWslDistributions;
    const auto wslQueryOverride = options.queryWslDistributions;
    options = normalizedOptions(options);
    if (hasCustomWslLister) {
        options.listWslDistributions = customWslLister;
    } else {
        // 以 detect() 看到的最终开关为准。SettingsDialog / MainWindow 会先取
        // defaultOptions()，再把 allowWslProcessQuery 设为 false；若这里仍使用更早捕获的
        // true，GUI 线程就会同步等待 wsl.exe 超时。
        const bool allowProcessQuery = options.allowWslProcessQuery;
        if (wslQueryOverride) {
            options.listWslDistributions = [wslQueryOverride, allowProcessQuery]() {
                return wslQueryOverride(allowProcessQuery);
            };
        } else {
            options.listWslDistributions = [allowProcessQuery]() {
                return defaultListWslDistributions(allowProcessQuery);
            };
        }
    }
    if (options.windowsPlatform) {
        return detectWindowsProfiles(options);
    }
    return detectPosixProfiles(options);
}

/**
 * @brief 按持久化 id 解析默认档案；首选已卸载时回退到平台默认。
 * @param profiles detect() 的结果。
 * @param preferredId 用户上次选择的稳定 id；空表示从未选择。
 * @return 仍可用的档案；列表为空时返回无效档案。
 */
LocalShellProfile LocalShellCatalog::resolveDefault(const QList<LocalShellProfile> &profiles,
                                                    const QString &preferredId)
{
    const QString trimmedId = preferredId.trimmed();
    if (!trimmedId.isEmpty()) {
        const LocalShellProfile preferred = findById(profiles, trimmedId);
        if (preferred.isValid()) {
            return preferred;
        }
        // 用户上次选中的环境已被卸载：不能继续拿失效路径去 CreateProcess，否则每次开
        // 本地终端都会失败。回退到下面的平台默认，并让调用方把新的默认写回设置。
    }

    const QStringList fallbackIds =
#if defined(Q_OS_WIN)
        QStringList{QStringLiteral("pwsh"),
                    QStringLiteral("windows-powershell"),
                    QStringLiteral("cmd")};
#else
        QStringList{QStringLiteral("posix-login")};
#endif
    for (const QString &id : fallbackIds) {
        const LocalShellProfile candidate = findById(profiles, id);
        if (candidate.isValid()) {
            return candidate;
        }
    }
    for (const LocalShellProfile &profile : profiles) {
        if (profile.isValid()) {
            return profile;
        }
    }
    return {};
}

/**
 * @brief 按稳定 id 查找档案。
 * @param profiles 探测结果。
 * @param id 目标 id；空白视为未找到。
 * @return 命中的档案；否则返回无效档案。
 */
LocalShellProfile LocalShellCatalog::findById(const QList<LocalShellProfile> &profiles,
                                              const QString &id)
{
    const QString trimmed = id.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    for (const LocalShellProfile &profile : profiles) {
        if (profile.id == trimmed) {
            return profile;
        }
    }
    return {};
}

/**
 * @brief 把 wsl.exe -l -q 的原始输出解码为发行版名称。
 * @param rawOutput 进程标准输出；Windows 上通常是 UTF-16LE。
 * @return 去掉空行、默认标记和帮助提示后的名称；无法解码时返回空列表。
 */
QStringList LocalShellCatalog::decodeWslDistributionList(const QByteArray &rawOutput)
{
    if (rawOutput.isEmpty()) {
        return {};
    }

    QString text;
    const auto looksLikeUtf16Le = [](const QByteArray &bytes) {
        if (bytes.size() >= 2
            && static_cast<unsigned char>(bytes.at(0)) == 0xFF
            && static_cast<unsigned char>(bytes.at(1)) == 0xFE) {
            return true;
        }
        // UTF-16LE 的 ASCII 发行版名表现为 “U \\0 b \\0 ...”。抽样偶数字节即可区分 UTF-8。
        if (bytes.size() < 4 || (bytes.size() % 2) != 0) {
            return false;
        }
        int nulOdd = 0;
        const int sample = qMin(bytes.size(), 64);
        for (int index = 1; index < sample; index += 2) {
            if (bytes.at(index) == '\0') {
                ++nulOdd;
            }
        }
        return nulOdd >= 2;
    };

    if (looksLikeUtf16Le(rawOutput)) {
        const char16_t *utf16 = reinterpret_cast<const char16_t *>(rawOutput.constData());
        qsizetype length = rawOutput.size() / 2;
        if (length > 0 && utf16[0] == 0xFEFF) {
            ++utf16;
            --length;
        }
        text = QString::fromUtf16(utf16, length);
    } else {
        text = QString::fromUtf8(rawOutput);
    }

    QStringList names;
    const QStringList lines = text.split(QRegularExpression(QStringLiteral("[\\r\\n]+")),
                                         Qt::SkipEmptyParts);
    for (QString line : lines) {
        line.replace(QChar(u'\0'), QString());
        line = line.trimmed();
        if (line.startsWith(QLatin1Char('*'))) {
            line = line.mid(1).trimmed();
        }
        if (line.isEmpty()) {
            continue;
        }
        // wsl.exe 在未安装发行版时会打印帮助或错误提示，不能把这些句子当成发行版名。
        if (line.contains(QLatin1String("Windows Subsystem for Linux"), Qt::CaseInsensitive)
            || line.contains(QLatin1String("wsl.exe"), Qt::CaseInsensitive)
            || line.contains(QLatin1String("Copyright"), Qt::CaseInsensitive)) {
            continue;
        }
        if (!names.contains(line)) {
            names.append(line);
        }
    }
    return names;
}

/**
 * @brief 按 Windows CRT 规则引用单个命令行参数。
 * @param argument 原始参数，可含空格、引号或反斜杠。
 * @return 可拼进 CreateProcess 命令行的片段。空参数返回 ""。
 *
 * 本函数不处理 cmd.exe 的 %、&、!；那些字符必须走 quoteCmdArgument 与环境变量传参。
 */
QString LocalShellCatalog::quoteWindowsArgument(const QString &argument)
{
    if (argument.isEmpty()) {
        return QStringLiteral("\"\"");
    }

    const bool needsQuotes = argument.contains(QLatin1Char(' '))
        || argument.contains(QLatin1Char('\t'))
        || argument.contains(QLatin1Char('"'));
    if (!needsQuotes) {
        return argument;
    }

    QString quoted;
    quoted.append(QLatin1Char('"'));
    int backslashes = 0;
    for (const QChar character : argument) {
        if (character == QLatin1Char('\\')) {
            ++backslashes;
            continue;
        }
        if (character == QLatin1Char('"')) {
            quoted.append(QString(backslashes * 2 + 1, QLatin1Char('\\')));
            quoted.append(QLatin1Char('"'));
            backslashes = 0;
            continue;
        }
        if (backslashes > 0) {
            quoted.append(QString(backslashes, QLatin1Char('\\')));
            backslashes = 0;
        }
        quoted.append(character);
    }
    if (backslashes > 0) {
        quoted.append(QString(backslashes * 2, QLatin1Char('\\')));
    }
    quoted.append(QLatin1Char('"'));
    return quoted;
}

/**
 * @brief 由程序路径和参数生成供 CommandLineToArgvW 解析的 Windows 命令行。
 * @param program 可执行文件路径。
 * @param arguments 不含程序名的参数列表。
 * @return 已逐段按 CRT 规则引用的完整命令行。
 */
QString LocalShellCatalog::windowsCommandLine(const QString &program, const QStringList &arguments)
{
    // 本函数只服务 Windows CreateProcess，必须始终产出反斜杠路径。若改用
    // QDir::toNativeSeparators，在 macOS/Linux 测试机上会留下正斜杠，和真实 Windows
    // 命令行不一致，路径含空格时的引用结果也无法在非 Windows 上锁定。
    QString command = quoteWindowsArgument(toWindowsNativePath(program));
    for (const QString &argument : arguments) {
        command.append(QLatin1Char(' '));
        // 只转换盘符路径。/k、--login 这类开关以斜杠开头，不能被改成反斜杠。
        const bool windowsPath = argument.size() >= 2 && argument.at(0).isLetter()
            && argument.at(1) == QLatin1Char(':');
        command.append(quoteWindowsArgument(windowsPath ? toWindowsNativePath(argument)
                                                        : argument));
    }
    return command;
}

/**
 * @brief 返回 Cmder 初始化脚本路径所用的环境变量名。
 * @return 稳定键名 SHELLIUM_CMDER_INIT。
 */
QString LocalShellCatalog::cmderInitEnvironmentKey()
{
    return QStringLiteral("SHELLIUM_CMDER_INIT");
}

/**
 * @brief 按 cmd.exe 规则引用单个命令载荷参数。
 * @param argument 原始参数。
 * @return 始终带双引号的片段；内部引号写成 ""。
 */
QString LocalShellCatalog::quoteCmdArgument(const QString &argument)
{
    // cmd 始终按“带引号的一段”理解路径，空参数也要写成 ""，否则 /k 后面会吞掉后续开关。
    QString quoted;
    quoted.append(QLatin1Char('"'));
    for (const QChar character : argument) {
        if (character == QLatin1Char('"')) {
            // cmd 用成对双引号表示字面引号，反斜杠在这里没有转义含义。
            quoted.append(QLatin1String("\"\""));
            continue;
        }
        quoted.append(character);
    }
    quoted.append(QLatin1Char('"'));
    return quoted;
}

/**
 * @brief 为 cmd.exe 生成命令行。
 * @param program cmd.exe 路径。
 * @param arguments 不含程序名的参数。
 * @return 程序名按 CRT 引用、/k 或 /c 之后按 cmd 规则引用的完整命令行。
 */
QString LocalShellCatalog::windowsCmdCommandLine(const QString &program,
                                                 const QStringList &arguments)
{
    // argv[0] 仍由 CreateProcess / CRT 解析，必须用 quoteWindowsArgument。
    QString command = quoteWindowsArgument(toWindowsNativePath(program));
    bool inCmdPayload = false;
    for (const QString &argument : arguments) {
        command.append(QLatin1Char(' '));
        if (!inCmdPayload) {
            // /d、/v:off、/k 是 cmd 自己的开关，保持原样，不能改成 CRT 引用或反斜杠。
            command.append(argument);
            const QString lowered = argument.toLower();
            if (lowered == QLatin1String("/k") || lowered == QLatin1String("/c")) {
                inCmdPayload = true;
            }
            continue;
        }
        // Cmder 使用 /s /k，cmd 会先剥掉命令最外层引号。保留内层引号保护展开后的
        // 脚本路径，直接运行批处理，避免 CALL 再次展开路径中的 %变量名%。
        if (arguments.contains(QStringLiteral("/s"))) {
            command.append(QLatin1Char('"') + quoteCmdArgument(argument) + QLatin1Char('"'));
        } else {
            command.append(quoteCmdArgument(argument));
        }
    }
    return command;
}
