#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

#include <functional>

/**
 * @brief 一条可启动的本地终端档案。
 *
 * 稳定 id 用于持久化“默认本地 Shell”，显示名只给界面看。程序路径、参数和环境变量共同
 * 决定 LocalShellWorker 如何在内嵌 ConPTY / POSIX PTY 里启动进程：Git Bash、Cygwin、
 * MSYS2 走 bash --login -i，Cmder 走 cmd /k vendor/init.bat，绝不拉起 mintty、Cmder.exe
 * 这类 GUI 包装器，否则用户会看到一个脱离 Shellium 的外部窗口。
 */
struct LocalShellProfile {
    /** @brief 持久化与界面识别共用的稳定标识，不随显示语言变化。 */
    QString id;
    /** @brief 欢迎页与设置下拉展示的名称；专有产品名不翻译，WSL 发行版名来自系统。 */
    QString displayName;
    /** @brief 实际 CreateProcess / exec 的程序路径或 PATH 中的可执行名。 */
    QString program;
    /** @brief 传给该程序的参数，不含 program 自身。 */
    QStringList arguments;
    /**
     * @brief 需要覆盖或追加到子进程环境中的变量。
     *
     * 只放入该档案启动所必需的键（例如 MSYS2 的 MSYSTEM），其余环境从父进程继承，避免
     * 把整份环境复制进档案后与用户后来改过的系统环境脱节。
     */
    QHash<QString, QString> environment;

    /**
     * @brief 判断档案是否具备启动所需的最小字段。
     * @return id 与 program 均非空时返回 true。
     */
    [[nodiscard]] bool isValid() const
    {
        return !id.trimmed().isEmpty() && !program.trimmed().isEmpty();
    }
};

/**
 * @brief 本地 Shell 探测时可注入的查找后端。
 *
 * 生产环境使用真实文件系统、PATH、注册表和 `wsl.exe`；测试注入替身即可在 macOS/Linux
 * 上覆盖 Windows 安装路径、带空格目录和 WSL 发行版列表，而不依赖本机真的装了这些产品。
 * 所有回调都在调用 detect() 的线程执行，调用方若在后台探测，回调不得触碰 QWidget。
 */
struct LocalShellDetectOptions {
    /**
     * @brief 判断路径是否存在。
     * @param path 绝对或相对路径。
     * @return 存在返回 true。
     */
    std::function<bool(const QString &path)> pathExists;

    /**
     * @brief 判断路径是否为可执行文件。
     * @param path 待检查路径。
     * @return 可执行返回 true。
     */
    std::function<bool(const QString &path)> isExecutable;

    /**
     * @brief 在 PATH 中查找可执行文件。
     * @param executableName 不含目录的文件名，例如 pwsh.exe。
     * @return 找到时返回绝对路径，否则返回空串。
     */
    std::function<QString(const QString &executableName)> findOnPath;

    /**
     * @brief 读取环境变量。
     * @param name 变量名。
     * @return 未设置时返回空串。
     */
    std::function<QString(const QString &name)> environmentValue;

    /**
     * @brief 枚举已安装的 WSL 发行版名称。
     * @return 发行版显示名列表；失败或超时应返回空列表而不是抛异常。
     *
     * 实现必须带超时：`wsl.exe -l -q` 在 WSL 服务未就绪时可能长时间挂起，不能堵住欢迎页。
     */
    std::function<QStringList()> listWslDistributions;

    /**
     * @brief 是否允许启动 `wsl.exe` 查询发行版。
     *
     * 欢迎页在后台线程探测时应保持 true。设置对话框在 GUI 线程填充下拉框时改为 false，
     * 只走注册表回退，避免 `wsl.exe` 超时把设置窗口卡住数秒。
     *
     * detect() 必须在回调尚未被调用方注入时，按本字段的**最终值**构造
     * listWslDistributions。defaultOptions() 不得提前把 true 捕获进闭包，否则调用方随后
     * 改成 false 也不会生效。
     */
    bool allowWslProcessQuery = true;

    /**
     * @brief 默认 WSL 枚举的可注入替身，收到 detect() 最终采用的 allowWslProcessQuery。
     * @param allowProcessQuery 与选项字段一致；false 表示禁止启动 wsl.exe。
     * @return 发行版名称列表；失败时返回空列表。
     *
     * 生产代码保持为空，此时走系统实现。自定义 listWslDistributions 优先于本回调。
     * 非 Windows 测试机不会真正执行 wsl.exe，本注入点用来证明设置页把查询关掉之后，
     * detect 没有继续使用 defaultOptions() 阶段捕获的 true。
     */
    std::function<QStringList(bool allowProcessQuery)> queryWslDistributions;

    /**
     * @brief 为 true 时按 Windows 规则探测；为 false 时按 POSIX 规则探测。
     *
     * 默认跟随编译平台。测试可强制 Windows 规则，从而在非 Windows 机器上验证八种终端。
     */
    bool windowsPlatform =
#if defined(Q_OS_WIN)
        true;
#else
        false;
#endif
};

/**
 * @brief 探测本机可启动的本地终端，并解析默认档案。
 *
 * 探测顺序覆盖常见安装路径、PATH、环境变量和（Windows 上）注册表。结果按稳定 id 去重，
 * 同一产品只保留第一条可用档案。本类不持有状态，可在后台线程调用 detect()。
 */
class LocalShellCatalog final {
public:
    /**
     * @brief 返回填好真实系统后端的默认探测选项。
     * @return 文件系统、PATH 和环境变量回调已就绪的选项。
     *
     * 故意不绑定 listWslDistributions：该回调依赖调用方稍后可能改写的
     * allowWslProcessQuery，必须留给 detect() 按最终选项构造。
     */
    [[nodiscard]] static LocalShellDetectOptions defaultOptions();

    /**
     * @brief 枚举已安装的 WSL 发行版。
     * @param allowProcessQuery true 时先调用带超时的 `wsl.exe -l -q`，失败再读注册表；
     *        false 时只读注册表，供不能阻塞界面的路径使用。
     * @return 发行版名称；非 Windows 平台返回空列表。
     */
    [[nodiscard]] static QStringList installedWslDistributions(bool allowProcessQuery);

    /**
     * @brief 探测当前机器上可启动的本地终端。
     * @param options 查找后端；缺省回调会在内部补成 defaultOptions() 的对应实现。
     * @return 按展示顺序排列的可用档案；没有任何可用项时仍可能包含 POSIX 登录 Shell 或
     *         Windows 的 cmd 兜底，避免欢迎页完全空白。
     *
     * 本函数可能启动带超时的 `wsl.exe` 并访问磁盘，禁止在未加超时的 GUI 线程长时间调用；
     * 欢迎页应放到 QtConcurrent 后台任务中。失败的单项探测会被跳过，不会让整次探测失败。
     *
     * 若调用方没有注入 listWslDistributions，本函数按 options.allowWslProcessQuery 的最终
     * 值构造默认枚举回调，保证“先 defaultOptions()、再关闭查询”对设置页和新建标签生效。
     */
    [[nodiscard]] static QList<LocalShellProfile> detect(
        LocalShellDetectOptions options = {});

    /**
     * @brief 按持久化 id 解析默认档案；卸载后回退到下一可用项。
     * @param profiles detect() 的结果。
     * @param preferredId 用户上次选择的稳定 id；空表示从未选择。
     * @return 仍可用的首选档案；首选已卸载或不在列表中时回退到平台默认；列表为空时返回
     *         无效档案。
     */
    [[nodiscard]] static LocalShellProfile resolveDefault(
        const QList<LocalShellProfile> &profiles,
        const QString &preferredId);

    /**
     * @brief 按稳定 id 查找档案。
     * @param profiles 探测结果。
     * @param id 目标 id。
     * @return 找到时返回该档案；否则返回无效档案。
     */
    [[nodiscard]] static LocalShellProfile findById(const QList<LocalShellProfile> &profiles,
                                                    const QString &id);

    /**
     * @brief 把 `wsl.exe -l -q` 的原始输出解码为发行版名称。
     * @param rawOutput 进程标准输出；Windows 上通常是 UTF-16LE，也可能夹杂 BOM 或 UTF-8。
     * @return 去掉空行、默认发行版标记和“Windows Subsystem for Linux”提示后的名称列表。
     *
     * 解码失败时返回空列表，调用方应再尝试注册表回退，而不是把乱码当成发行版名。
     */
    [[nodiscard]] static QStringList decodeWslDistributionList(const QByteArray &rawOutput);

    /**
     * @brief 按 Windows CRT 规则引用单个命令行参数。
     * @param argument 原始参数，可含空格、引号或反斜杠。
     * @return 可直接拼进 CreateProcess 命令行的片段。
     *
     * 路径含空格时若不加引号，`C:\Program Files\Git\bin\bash.exe` 会被拆成两个参数，
     * 子进程根本启动不了。本函数对所有平台可见，便于在非 Windows 测试里锁定规则。
     * CRT 规则不处理 cmd.exe 的 `%`、`&`、`!`，启动 cmd 必须改走 quoteCmdArgument()。
     */
    [[nodiscard]] static QString quoteWindowsArgument(const QString &argument);

    /**
     * @brief 由程序路径和参数生成 Windows 命令行。
     * @param program 可执行文件路径。
     * @param arguments 不含程序名的参数列表。
     * @return 已逐段按 CRT 规则引用的完整命令行。
     *
     * 适用于 bash、pwsh、wsl 等由 CommandLineToArgvW 解析的程序。cmd.exe 会再次按自己的
     * 规则解析 /k 之后的文本，必须改用 windowsCmdCommandLine()。
     */
    [[nodiscard]] static QString windowsCommandLine(const QString &program,
                                                    const QStringList &arguments);

    /**
     * @brief 按 cmd.exe 规则引用单个命令载荷参数。
     * @param argument 原始参数；可含空格、`&`、`%`、`!` 或引号。
     * @return 始终带双引号的片段；内部引号按 cmd 规则写成 `""`。
     *
     * cmd 不使用 CRT 的反斜杠转义。`%VAR%` 即使位于引号内仍会展开，因此含用户路径的
     * Cmder 启动不得把路径直接放进命令行，而应通过环境变量间接传递。
     */
    [[nodiscard]] static QString quoteCmdArgument(const QString &argument);

    /**
     * @brief 为 cmd.exe 生成命令行：程序名走 CRT 引用，/k 之后走 cmd 引用。
     * @param program cmd.exe 路径。
     * @param arguments 不含程序名的参数，例如 /d、/v:off、/s、/k、%SHELLIUM_CMDER_INIT%。
     * @return 可供 CreateProcessW 使用的完整命令行。
     *
     * CreateProcess 仍按 CRT 规则拆出 argv[0]；cmd 启动后才用自己的解析器处理 /k 载荷。
     * 两套规则混用会导致带空格或 `&` 的路径被拆开或当成第二条命令执行。
     */
    [[nodiscard]] static QString windowsCmdCommandLine(const QString &program,
                                                       const QStringList &arguments);

    /**
     * @brief Cmder 初始化脚本路径所写入的环境变量名。
     * @return 稳定键名 SHELLIUM_CMDER_INIT。
     *
     * 路径只放进子进程环境块，不出现在 cmd 命令行上，从而避开 `%`、`&`、`!` 被 cmd 解析。
     */
    [[nodiscard]] static QString cmderInitEnvironmentKey();
};
