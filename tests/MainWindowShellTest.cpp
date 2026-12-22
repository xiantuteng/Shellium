#include "app/FirstRunOnboarding.h"
#include "app/MainWindow.h"
#include "productivity/QuickCommandPopup.h"
#include "i18n/LocalizationService.h"
#include "core/ConnectionTarget.h"
#include "core/HostRecord.h"
#include "security/Vault.h"
#include "settings/TerminalSettings.h"
#include "storage/ApplicationDatabase.h"
#include "terminal/TerminalPane.h"
#include "terminal/TerminalSearchBar.h"
#include "terminal/TerminalView.h"
#include "sftp/RemoteFileManagerWidget.h"
#include "terminal/TerminalWorkspace.h"
#include "terminal/TerminalWorkspaceGroup.h"
#include "ui/HostDistributionIcon.h"
#include "ui/FirstRunConfigDialog.h"
#include "ui/HostManagerWidget.h"
#include "ui/WelcomeWorkspaceWidget.h"
#include "ui/ToolTipPolicy.h"
#include "ui/SettingsDialog.h"
#include "ui/SettingsWidgets.h"
#include "ui/SessionTabBar.h"
#include "ui/SessionTabStrip.h"
#include "ui/SessionTabDropOverlay.h"
#include "ui/ButtonCursorPolicy.h"

#include <QAbstractButton>
#include <QApplication>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QAbstractItemDelegate>
#include <QAction>
#include <QMouseEvent>
#include <QStyleOptionViewItem>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QTimer>
#include <QListWidget>
#include <QCursor>
#include <QImage>
#include <QMenu>
#include <QMenuBar>
#include <QSignalSpy>
#include <QRegularExpression>
#include <QPointer>
#include <cmath>
#include <functional>
#include <QStackedWidget>
#include <QSplitter>
#include <QSplitterHandle>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QColor>
#include <QMessageBox>
#include <QPushButton>
#include <QStyleFactory>
#include <QScopeGuard>
#include <QStyle>
#include <QTest>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
#include <QVariantAnimation>

#include <algorithm>
#include <memory>
#include <optional>

/**
 * @brief 覆盖主窗口外壳的三条会话入口规则：启动空态、"+"新建、"+"的位置。
 *
 * 这些行为全部由窗口构造和标签生命周期决定，不依赖任何服务器；用例使用内存数据库并开启
 * QStandardPaths 测试模式，因此既不读也不写用户真实的主机、凭据与日志。
 */
class MainWindowShellTest final : public QObject {
    Q_OBJECT

private slots:
    /**
     * @brief 焦点在终端里按"显示/隐藏远程文件管理"快捷键必须切换当前标签的文件管理。
     *
     * 动作曾只创建不挂到任何控件上，Qt 不会为它注册快捷键，按下毫无反应。
     */
    void toggleFileManagerShortcutWorksFromTerminal();
    /** @brief 真实窗口应用主题时不得输出未知样式属性警告，且所有按钮仍保持手型。 */
    void themeStylesDoNotWarnAboutUnknownProperties();
    /** @brief 各语言的连接提示之后，下一段输出必须从行首开始。 */
    void translatedConnectionNoticeReturnsToFirstColumn();
    /** @brief 终端右键菜单的复制、粘贴、全选必须跟随界面语言，不能依赖未分发的 Qt 自带译文。 */
    void terminalContextMenuFollowsInterfaceLanguage();
    void initTestCase();
    void startsWithBrandPlaceholderInsteadOfTerminal();
    void newTabButtonOpensWelcomePage();
    void newTabButtonFollowsTheLastTab();
    void newTabButtonDoesNotFlashTheTabBar();
    void terminalSearchBarIsEmbeddedAndNavigatesMatches();
    void terminalSearchBarReportsNoResultsAndClosesWithEscape();
    void terminalSearchBarPrefillsSingleLineSelection();
    void searchActionOpensEmbeddedBarInsteadOfDialog();
    void manualRecoveryCloseKeyClosesTheTab();
    void destroyingWindowWithOpenTabsIsSafe();
    void emptyStateKeepsNewTabButtonNextToTheTitleIdentity();
    void sidebarPushButtonsShareTheNewHostButtonHeight();
    /** @brief Windows/Linux 产品名、标签与自绘窗口按钮必须共用唯一的无边框标题行。 */
    void desktopPlatformsUseProductTitleAndCustomWindowControls();
    void macTitleRowExtendsIntoNativeTitleBar();
    void sidebarWidthIsRestoredOnNextLaunch();
    /** @brief 侧边栏显隐使用连续尺寸动画，且收起后再次展开能恢复用户宽度。 */
    void sidebarToggleAnimatesAndRestoresWidth();
    /** @brief 文件管理从右侧连续滑入滑出，末段不受内部最小宽度约束，反向操作保留宽度。 */
    void remoteFilesSlideContinuously();
    /**
     * @brief 终端右键“上传到当前远程目录”必须传到终端自己的工作目录。
     *
     * 文件管理器可以停在另一条路径上；这次上传不能跟着地址框走。
     */
    void terminalContextMenuUploadsToTerminalDirectoryNotFileManager();
    /** @brief 关闭确认提示后，双击分隔条直接收起侧边栏而不弹出模态框。 */
    void sidebarDividerDoubleClickHidesWithoutPromptWhenDisabled();
    /** @brief 菜单切换即时缩小侧栏并持久化，重启恢复紧凑模式且可切回宽松。 */
    void sidebarDensityPersistsAndRestores();
    /** @brief 导航轨中工作空间入口紧跟主机入口，页面索引与点击路由保持不变。 */
    void workspacesNavigationButtonFollowsHosts();
    /** @brief 再次点击已选中的导航按钮收起侧栏，再点一次重新展开。 */
    void clickingActiveNavigationButtonTogglesSidebar();
    /** @brief 已选中的导航按钮在悬停时必须换一种背景色，提示它仍可点击。 */
    void activeNavigationButtonChangesBackgroundOnHover();
    /** @brief 标签溢出时"+"左侧出现标签列表按钮，弹层列出全部标签并支持 Cmd+数字切换。 */
    void tabSwitcherAppearsOnOverflowAndSwitchesTabs();

    /**
     * @brief 效率工具页的"新建片段/删除"挂在共享标题行，与主机页动作条互斥显示：
     * 切到效率工具只出现前者，切回主机只出现后者。
     */
    void productivityHeaderActionsShareSidebarTitleRow();

    /**
     * @brief 终端里按 Cmd+K 弹出片段面板、按 Cmd+1 在该终端执行；随后 Cmd+J 的历史面板第一项
     * 就是刚执行的命令。
     *
     * 走真实窗口快捷键与本地 Shell：只测面板控件测不到"快捷键是否注册、命令是否真的送进
     * 弹出时那个终端并写入历史"。
     */
    void quickSnippetAndHistoryShortcutsRunOnCurrentTerminal();
    void menuActionShortcutsFireFromMainWindow();

    /**
     * @brief 命令面板改用与 Cmd+K 相同的浮层：快捷键打开、按名称筛选、回车触发对应动作。
     *
     * 断言动作真的被触发（终端查找条出现），而不只是面板关闭：面板下标与动作列表一旦
     * 错位，关掉面板却触发了别的动作也会"看起来正常"。
     */
    void commandPaletteUsesQuickPopupAndTriggersAction();
    /** @brief 任意侧栏页、侧栏收起、焦点在终端时，Shift+Cmd+F 都要切回主机页并聚焦搜索框。 */
    void hostSearchShortcutSwitchesToHostsPageFromAnywhere();
    /** @brief 激活端口转发页或在该页上切换标签时，主机选择器必须跟随当前终端的主机。 */
    void forwardingPageFollowsActiveTerminalHost();
    /** @brief 组合搜索栏内部输入框获得焦点时，外框必须换成强调色描边，与普通输入框一致。 */
    void compositeSearchBarsHighlightBorderOnFocus();
    void messageBoxDefaultButtonIsHighlighted();
    void sidebarSelectionAndHoverStandOutFromBackground();
    void navigationRailSelectionAndHoverStandOut();

    /**
     * @brief 浅色主题下效率工具标题右侧"片段/历史"图标按钮的选中态必须一眼可辨，且切换器
     * 紧跟标题、位于"新建片段"左侧。
     *
     * 直接对渲染结果取样比较选中与未选中按钮的底色差：只检查 isChecked 测不出样式表没把
     * 选中底色画出来的情况。
     */
    void productivityViewSwitcherSelectionIsVisibleInLightTheme();
    /**
     * @brief 片段行里的命令预览是纯等宽文字：不能再画底色块/边框，左缘与片段名对齐。
     *
     * 对整窗渲染结果取样：命令行尾的空白处必须与行底色一致。
     */
    void snippetCommandPreviewHasNoBox();
    /** @brief "片段 / 历史"切换器底座不画描边：底座外缘像素必须与底座内部同色。 */
    void productivityViewSwitcherHasNoBorder();
    void duplicateMenuItemOpensASecondCopyOfTheTab();

    /** @brief 把终端拖入此前选中的标签后必须原位合并为可重命名的工作空间标签；
     *         拖出标签栏期间必须亮出跟随光标的浮动快照与中央落点提示层。 */
    void draggingTerminalIntoSelectedTabCreatesWorkspace();
    void droppingTerminalOnLowerHalfStacksWorkspaceVertically();

    /** @brief 分屏模式必须禁用远程文件管理，切换模式则恢复单终端完整能力。 */
    void workspaceLayoutControlsRemoteFileAvailability();

    /** @brief 把成员停靠到另一成员的某条边必须构建/解包递归 QSplitter 树。 */
    void dockingTerminalBuildsRecursiveSplitterTree();

    /** @brief 拖动组内某终端的会话状态栏必须亮出浮动快照与落点高亮，并在松手后重排分屏。 */
    void draggingTerminalHeaderReDocksWithinWorkspace();
    void draggingWorkspaceMemberToTitleBarDetachesIt();

    /** @brief 从标签栏拖入既有工作空间时，落点半区必须走与内部拖动相同的命中逻辑。 */
    void externalDropHintResolvesToDockTarget();

    /** @brief 工作空间成员标题栏必须有广播/布局切换/关闭三个按钮，广播开关整体同步。 */
    void workspaceMemberHeaderControls();
    void workspaceSidebarListsMembersNumbersDuplicatesAndCloses();

    /** @brief 终端上报的发行版必须落库并让侧栏立刻换成对应图标，重启后依然保持。 */
    void detectedDistributionIsPersistedAndShownInSidebar();

    /** @brief 切换界面语言后，常驻菜单栏必须就地重译，切回来也要恢复。 */
    void languageChangeRetranslatesMenuBar();
    /** @brief 欢迎页应展示最近仍存在的主机，并过滤已删除记录。 */
    void welcomePageShowsRecentHostsAndFiltersMissingOnes();
    /** @brief 欢迎页应提供新建连接入口，并在探测完成后列出本地终端分区。 */
    void welcomePageOffersNewConnectionAndLocalTerminals();
    /** @brief 验证全局悬停提示的圆角与深浅主题背景。 */
    void globalToolTipUsesTheme();
    /**
     * @brief 同一主机的重复成功记录不得把更早但仍有效的其他主机挤出最近列表。
     *
     * 旧实现只预取 limit 的固定倍数，重复记录会占满窗口。
     */
    void recentHostsSurviveDuplicateHistoryPrefetch();
    /**
     * @brief 真实主窗口初始化后应能弹出首次向导，关闭后二次启动不得再出现。
     */
    void firstRunWizardClosesAndDoesNotReturnOnSecondLaunch();
    /** @brief 首次配置保存失败时必须在对话框内给出可见原因，且 Continue 不得关闭窗口。 */
    void firstRunDialogShowsVisibleSaveFailure();

private:
    ApplicationDatabase *m_database = nullptr;
    CredentialVault *m_vault = nullptr;
};

/**
 * @brief 通过真实连接入口和已编译译文复现换行丢失回车的问题。
 * 无参数、无返回值；断言失败时报告语言和实际排版。只使用本机端口，且不等待认证。
 */
void MainWindowShellTest::translatedConnectionNoticeReturnsToFirstColumn()
{
    LocalizationService localization;
    // 优先覆盖本次截图对应的简体中文，再遍历其他语言，避免其他译文先失败而掩盖复现。
    QStringList languages = LocalizationService::supportedLanguages();
    languages.removeAll(QStringLiteral("zh_CN"));
    languages.prepend(QStringLiteral("zh_CN"));
    for (const QString &language : languages) {
        QVERIFY(localization.apply(language));
        TerminalPane pane;
        ConnectionTarget target;
        // 本用例只检查同步输出的连接提示，不处理事件队列中的网络结果；面板析构会停止线程。
        target.host = QStringLiteral("127.0.0.1");
        target.port = 1;
        target.username = QStringLiteral("test");
        pane.connectToHost(target);
        auto *view = pane.findChild<TerminalView *>();
        QVERIFY(view != nullptr);
        view->appendTerminalOutput(QByteArrayLiteral("NEXT"));
        // terminalPlainText 会同步刷新文档，无需等待远端响应或定时器，避免网络状态干扰断言。
        const QStringList lines = pane.terminalPlainText().split(QLatin1Char('\n'));
        QVERIFY2(lines.size() >= 2, qPrintable(language));
        QVERIFY2(lines.at(1).startsWith(QStringLiteral("NEXT")),
                 qPrintable(language + QStringLiteral(": ") + lines.at(1)));
    }
}

void MainWindowShellTest::terminalContextMenuFollowsInterfaceLanguage()
{
    // 菜单文字形如"复制\t⌘C"，只比较制表符前的标签。
    const auto menuLabels = []() {
        TerminalView view;
        std::unique_ptr<QMenu> menu(view.createTerminalContextMenu());
        QStringList labels;
        for (const QString &name : {QStringLiteral("edit-copy"), QStringLiteral("terminal-paste"),
                                    QStringLiteral("select-all")}) {
            const QAction *action = menu->findChild<QAction *>(name);
            labels.append(action == nullptr ? QString() : action->text().section(QLatin1Char('\t'), 0, 0));
        }
        return labels;
    };

    LocalizationService localization;
    QVERIFY(localization.apply(QStringLiteral("en")));
    const QStringList english = menuLabels();
    QCOMPARE(english, (QStringList{QStringLiteral("Copy"), QStringLiteral("Paste"),
                                   QStringLiteral("Select All")}));

    for (const QString &language : LocalizationService::supportedLanguages()) {
        if (language == LocalizationService::sourceLanguage()) {
            continue;
        }
        QVERIFY(localization.apply(language));
        const QStringList translated = menuLabels();
        for (qsizetype index = 0; index < english.size(); ++index) {
            QVERIFY2(!translated.at(index).isEmpty() && translated.at(index) != english.at(index),
                     qPrintable(language + QStringLiteral(": ") + translated.join(QLatin1Char('|'))));
        }
    }
    QVERIFY(localization.apply(QStringLiteral("en")));
}

void MainWindowShellTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    m_database = new ApplicationDatabase(ApplicationDatabase::inMemoryPath());
    QString error;
    QVERIFY2(m_database->initialize(&error), qPrintable(error));
    m_vault = new CredentialVault(*m_database);
}

/**
 * @brief 通过浅色和深色窗口构造、显示路径验证 QSS 与全局按钮策略共同生效。
 * 无参数、无返回值；未知属性警告或光标不符由 QtTest 报告为失败。
 * 使用独立内存数据库，避免主题配置影响其他用例，更不会写入用户真实设置。
 */
void MainWindowShellTest::themeStylesDoNotWarnAboutUnknownProperties()
{
    // 将真实样式引擎的警告升级为测试失败，防止只测光标却遗漏 QSS 控制台刷屏。
    QTest::failOnWarning(QRegularExpression(QStringLiteral("Unknown property .*")));
    ButtonCursorPolicy policy(*qApp);
    for (const QString &theme : {QStringLiteral("light"), QStringLiteral("dark")}) {
        ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        QVERIFY2(database.setSetting(QStringLiteral("appearance/theme"), theme, &error),
                 qPrintable(error));
        CredentialVault vault(database);
        MainWindow window(&database, &vault);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        const auto buttons = window.findChildren<QAbstractButton *>();
        QVERIFY(!buttons.isEmpty());
        for (QAbstractButton *button : buttons) {
            // 隐藏页面中的按钮也主动初始化，覆盖尚未被用户切换到的页面。
            button->ensurePolished();
            QCOMPARE(button->cursor().shape(), Qt::PointingHandCursor);
        }
    }
}

void MainWindowShellTest::startsWithBrandPlaceholderInsteadOfTerminal()
{
    MainWindow window(m_database, m_vault);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("WorkspaceStack"));
    auto *placeholder = window.findChild<QWidget *>(QStringLiteral("WorkspacePlaceholder"));
    QVERIFY(tabs != nullptr && stack != nullptr && placeholder != nullptr);

    QCOMPARE(tabs->count(), 0);
    QCOMPARE(stack->currentWidget(), placeholder);
    auto *title = window.findChild<QLabel *>(QStringLiteral("WorkspacePlaceholderTitle"));
    QVERIFY(title != nullptr);
    QCOMPARE(title->text(), QStringLiteral("Shellium"));
    // 新版开始页以左对齐标题和启动链接取代居中图标。
    QVERIFY(title->alignment().testFlag(Qt::AlignLeft));
    QVERIFY(window.findChild<QLabel *>(QStringLiteral("WelcomeStartTitle")));
}

/**
 * @brief 用真实自绘提示浮窗验证应用级主题，避免仅检查样式表字符串而漏掉平台底色覆盖。
 * 无参数和返回值。主题保存失败或未显示提示时由 Qt Test 报告失败。
 *
 * 同时覆盖欢迎页之外的侧栏导航按钮：它们的 setToolTip 经 Qt 的 ToolTip 事件走同一条路径。
 */
void MainWindowShellTest::globalToolTipUsesTheme()
{
    ToolTipPolicy policy(*qApp);
    MainWindow window(m_database, m_vault);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *service = window.findChild<TerminalSettingsService *>();
    QVERIFY(service);
    auto settings = service->currentSettings();
    for (const auto mode : {ThemeMode::Light, ThemeMode::Dark}) {
        settings.themeMode = mode;
        QString error;
        QVERIFY2(service->save(settings, &error), qPrintable(error));
        // 两次使用不同文本，确保 Qt 重新布局复用的提示标签。
        const bool light = mode == ThemeMode::Light;
        QToolTip::showText(QCursor::pos(), light ? QStringLiteral("192.0.2.10-运营2  ops@192.0.2.10") : QStringLiteral("Shellium  ·  SSH"), &window);
        QTRY_VERIFY(QToolTip::isVisible());
        QWidget *tip = nullptr;
        QWidget *native = nullptr;
        for (auto *widget : QApplication::topLevelWidgets()) {
            if (widget->isVisible() && widget->objectName() == QLatin1String("ShelliumToolTipBubble")) {
                tip = widget;
            } else if (widget->isVisible() && widget->objectName() == QLatin1String("qtooltip_label")) {
                native = widget;
            }
        }
        QVERIFY(tip);
        // 原生提示窗口必须完全透明，用户只能看到自绘浮窗。
        QVERIFY(native);
        QCOMPARE(native->windowOpacity(), 0.0);
        // 主窗口切换主题后也应维持 16px，以自绘文档和实际排版宽度为准。
        const QFont actualFont = static_cast<ToolTipBubble *>(tip)->contentFont();
        // 短文本无需换行，浮窗宽度至少应能容纳按 16px 度量的正文和两侧留白。
        QFont expectedFont = actualFont;
        expectedFont.setPixelSize(16);
        const int textWidth = QFontMetrics(expectedFont).horizontalAdvance(QToolTip::text());
        QVERIFY(tip->width() >= textWidth + 2 * ToolTipBubble::PaddingX);
        QCOMPARE(actualFont.pixelSize(), 16);
        const QImage image = tip->grab().toImage();
        // 四角位于圆角之外，必须完全透明，不能露出矩形底色。
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(image.width() - 1, image.height() - 1).alpha(), 0);
        // 预乘透明通道反算 RGB 时可能出现一个色阶的舍入误差。
        const QColor background = image.pixelColor(qRound(4 * image.devicePixelRatio()), image.height() / 2);
        const QColor expected(light ? "#ffffff" : "#21283b");
        QCOMPARE(background.alpha(), 230);
        QVERIFY(qAbs(background.red() - expected.red()) <= 1);
        QVERIFY(qAbs(background.green() - expected.green()) <= 1);
        QVERIFY(qAbs(background.blue() - expected.blue()) <= 1);
    }
    QToolTip::hideText();

    // 侧栏导航按钮：带 toolTip 的按钮收到 ToolTip 事件后，浮窗显示按钮文字。
    QToolButton *navigationButton = nullptr;
    for (auto *button : window.findChildren<QToolButton *>()) {
        if (button->isVisible() && !button->toolTip().isEmpty()) {
            navigationButton = button;
            break;
        }
    }
    QVERIFY(navigationButton);
    QHelpEvent help(QEvent::ToolTip, navigationButton->rect().center(),
                    navigationButton->mapToGlobal(navigationButton->rect().center()));
    QApplication::sendEvent(navigationButton, &help);
    QTRY_VERIFY(QToolTip::isVisible());
    QCOMPARE(QToolTip::text(), navigationButton->toolTip());
    bool bubbleVisible = false;
    for (auto *widget : QApplication::topLevelWidgets()) {
        bubbleVisible = bubbleVisible
            || (widget->isVisible() && widget->objectName() == QLatin1String("ShelliumToolTipBubble"));
    }
    QVERIFY(bubbleVisible);
    QToolTip::hideText();
}

void MainWindowShellTest::newTabButtonOpensWelcomePage()
{
    MainWindow window(m_database, m_vault);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *tabBar = window.findChild<QTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && tabBar != nullptr && newTabButton != nullptr);

    QTest::mouseClick(newTabButton, Qt::LeftButton);

    QCOMPARE(tabs->count(), 1);
    QCOMPARE(tabBar->count(), 1);
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("WorkspaceStack"));
    auto *welcome = window.findChild<WelcomeWorkspaceWidget *>();
    QCOMPARE(stack->currentWidget(), welcome);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    // 点击加号只展示开始页；明确选择终端后才在同一标签启动进程。
    QVERIFY(!workspace->activePane()->isConnected());
    QTRY_VERIFY(!welcome->detectedLocalShells().isEmpty());
    auto *link = welcome->findChildren<QPushButton *>(QRegularExpression(QStringLiteral("^WelcomeLocalShell_"))).value(0);
    QVERIFY(link);
    link->click();
    QCOMPARE(tabs->count(), 1);
    QCOMPARE(stack->currentWidget(), tabs);
    QTRY_VERIFY_WITH_TIMEOUT(workspace->activePane()->isConnected(), 8000);
    // 切回原标签时必须恢复真实终端，不能被第二个欢迎页覆盖。
    newTabButton->click();
    QCOMPARE(stack->currentWidget(), welcome);
    tabs->setCurrentIndex(0);
    QCOMPARE(stack->currentWidget(), tabs);
    QVERIFY(workspace->activePane()->isConnected());
}

void MainWindowShellTest::newTabButtonFollowsTheLastTab()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabBar = window.findChild<QTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabBar != nullptr && newTabButton != nullptr);
    QWidget *chrome = newTabButton->parentWidget();
    QVERIFY(chrome != nullptr);

    QTest::mouseClick(newTabButton, Qt::LeftButton);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    QCoreApplication::processEvents();

    // "+"必须紧跟最后一个标签，而不是被推到窗口最右端：两个标签只占标题行左侧一小段，
    // 此时按钮左边缘与最后一个标签右边缘之间只允许留下滚动箭头和间距的宽度。
    const int lastTabRight =
        tabBar->mapTo(chrome, tabBar->tabRect(tabBar->count() - 1).topRight()).x();
    const int buttonLeft = newTabButton->mapTo(chrome, QPoint(0, 0)).x();
    QVERIFY2(buttonLeft - lastTabRight < 80,
             qPrintable(QStringLiteral("新建按钮距最后一个标签 %1 像素，未跟随标签")
                            .arg(buttonLeft - lastTabRight)));
    QVERIFY2(buttonLeft > lastTabRight, "新建按钮必须位于最后一个标签右侧");

    // 标签多到溢出时，标签栏被压缩到可用宽度，"+"随之停在标题行末尾并保持可见——这正是
    // "固定在最右边"所要求的结果，无需为它单独写一条布局分支。
    for (int extra = 0; extra < 14; ++extra) {
        QTest::mouseClick(newTabButton, Qt::LeftButton);
    }
    QCoreApplication::processEvents();
    QVERIFY(newTabButton->isVisible());
    const int buttonRight = newTabButton->mapTo(chrome, QPoint(newTabButton->width(), 0)).x();
    QVERIFY2(buttonRight <= chrome->width(),
             "标签溢出时新建按钮不能被挤出标题行");
#ifdef Q_OS_MACOS
    QVERIFY2(chrome->width() - buttonRight < 80,
             "macOS 标签溢出时新建按钮必须固定在标题行最右端");
#else
    auto *minimizeButton = window.findChild<QToolButton *>(
        QStringLiteral("WindowMinimizeButton"));
    QVERIFY(minimizeButton != nullptr);
    const int controlsLeft = minimizeButton->mapTo(chrome, QPoint(0, 0)).x();
    QVERIFY2(controlsLeft - buttonRight < 80,
             "Windows/Linux 标签溢出时新建按钮必须紧靠右侧窗口按钮");
#endif
}

namespace {

/**
 * 记录标题栏标签栏每一次绘制时是否处于溢出态：装不下自己的标签、首个标签被卷出视口
 * 左缘，或滚动箭头亮起。标题行宽度充足时出现任何一种，都是用户看到的闪烁。
 */
class TabBarSqueezeProbe final : public QObject {
public:
    TabBarSqueezeProbe(QTabBar *bar, QWidget *scrollArrow)
        : m_bar(bar)
        , m_scrollArrow(scrollArrow)
    {
        m_bar->installEventFilter(this);
    }

    QStringList squeezedPaints;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (watched == m_bar && event->type() == QEvent::Paint
            && (m_bar->width() < m_bar->sizeHint().width()
                || (m_bar->count() > 0 && m_bar->mapToParent(m_bar->tabRect(0).topLeft()).x() < 0)
                || m_scrollArrow->isVisible())) {
            squeezedPaints << QStringLiteral("count=%1 width=%2 hint=%3 firstTabX=%4 arrow=%5")
                                  .arg(QString::number(m_bar->count()),
                                       QString::number(m_bar->width()),
                                       QString::number(m_bar->sizeHint().width()),
                                       QString::number(
                                           m_bar->mapToParent(m_bar->tabRect(0).topLeft()).x()),
                                       QString::number(m_scrollArrow->isVisible()));
        }
        return false;
    }

private:
    QTabBar *m_bar = nullptr;
    QWidget *m_scrollArrow = nullptr;
};

} // namespace

void MainWindowShellTest::newTabButtonDoesNotFlashTheTabBar()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabBar = window.findChild<SessionTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabBar != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    QTest::qWait(200);

    QToolButton *scrollLeft = nullptr;
    for (QToolButton *button : newTabButton->parentWidget()->findChildren<QToolButton *>()) {
        if (button->property("chromeRole").toString() == QStringLiteral("scrollLeft")) {
            scrollLeft = button;
        }
    }
    QVERIFY(scrollLeft != nullptr);

    // 标题行宽度绰绰有余，新增标签期间绘制出的任何一帧都不应处于溢出态：不能以旧宽度
    // 画出被挤压、左移的标签，也不能亮出滚动箭头。终端启动会在点击处理中途触发一次
    // 绘制，正是这一帧让用户看到闪烁。
    TabBarSqueezeProbe probe(tabBar, scrollLeft);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    QTest::qWait(200);

    QCOMPARE(tabBar->count(), 2);
    QCOMPARE(tabBar->currentIndex(), 1);
    QVERIFY2(probe.squeezedPaints.isEmpty(),
             qPrintable(QStringLiteral("标签栏以旧宽度绘制：")
                        + probe.squeezedPaints.join(QStringLiteral("; "))));
}

namespace {

/** @brief 查找用例共用的终端内容：三处 alpha，最新的一处在最下面。 */
const QByteArray kSearchFixture =
    QByteArrayLiteral("alpha one\r\nbeta\r\nalpha two\r\nalpha three\r\n");

/**
 * @brief 当前命中所在行的文本；没有选中命中时返回空字符串。
 *
 * 段文本末尾带着看不见的行高锚点字符。夹具内容是纯 ASCII，截到第一个非 ASCII 字符
 * 即可去掉锚点，不必依赖锚点的具体字符和个数（它们随本机字体而变）。
 */
QString currentMatchLine(const TerminalView *view)
{
    const QTextCursor cursor = view->textCursor();
    if (!cursor.hasSelection()) {
        return {};
    }
    QString line = cursor.block().text();
    for (qsizetype index = 0; index < line.size(); ++index) {
        if (line.at(index).unicode() > 0x7f) {
            line.truncate(index);
            break;
        }
    }
    return line.trimmed();
}

/** @brief 查找栏计数文字的期望值，按当前已安装的译文生成，不受先前用例切换语言影响。 */
QString expectedCount(const int current, const int total)
{
    return QCoreApplication::translate("TerminalSearchBar", "%1 of %2")
        .arg(QString::number(current), QString::number(total));
}

} // namespace

void MainWindowShellTest::terminalSearchBarIsEmbeddedAndNavigatesMatches()
{
    TerminalPane pane;
    pane.resize(800, 500);
    pane.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pane));
    auto *view = pane.findChild<TerminalView *>();
    QVERIFY(view != nullptr);
    view->appendTerminalOutput(kSearchFixture);

    auto *bar = pane.findChild<TerminalSearchBar *>(QStringLiteral("terminalSearchBar"));
    auto *input = pane.findChild<QLineEdit *>(QStringLiteral("terminalSearchInput"));
    auto *result = pane.findChild<QLabel *>(QStringLiteral("terminalSearchResult"));
    auto *previous = pane.findChild<QToolButton *>(QStringLiteral("terminalSearchPrevious"));
    auto *next = pane.findChild<QToolButton *>(QStringLiteral("terminalSearchNext"));
    QVERIFY(bar != nullptr && input != nullptr && result != nullptr
            && previous != nullptr && next != nullptr);
    QVERIFY2(bar->isHidden(), "查找栏默认不占用终端空间");

    pane.showSearchBar();
    QVERIFY(pane.isSearchBarVisible());
    // 嵌在面板内、位于终端正文上方，而不是独立的弹出窗口。
    QVERIFY(!bar->isWindow());
    QCOMPARE(bar->parentWidget(), &pane);
    QTRY_VERIFY(bar->geometry().bottom() < view->geometry().top());
    QCOMPARE(pane.window()->focusWidget(), input);

    // 边输入边查找，第一下落在最新（最下面）的输出上。
    QTest::keyClicks(input, QStringLiteral("alpha"));
    QCOMPARE(view->selectedTerminalText(), QStringLiteral("alpha"));
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha three"));
    QCOMPARE(result->text(), expectedCount(3, 3));
    QVERIFY(previous->isEnabled() && next->isEnabled());

    // Enter 向上找更早的输出，Shift+Enter 向下找更新的输出。
    QTest::keyClick(input, Qt::Key_Return);
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha two"));
    QCOMPARE(result->text(), expectedCount(2, 3));
    QTest::keyClick(input, Qt::Key_Return, Qt::ShiftModifier);
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha three"));

    // 下一个在最后一处之后环回到第一处，上一个从第一处环回到最后一处。
    QTest::mouseClick(next, Qt::LeftButton);
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha one"));
    QCOMPARE(result->text(), expectedCount(1, 3));
    QTest::mouseClick(previous, Qt::LeftButton);
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha three"));
    QCOMPARE(pane.window()->focusWidget(), input);

    // 继续输入时只要当前命中仍匹配就原地不动，计数随之收窄。
    QTest::mouseClick(previous, Qt::LeftButton);
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha two"));
    QTest::keyClicks(input, QStringLiteral(" t"));
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha two"));
    QCOMPARE(result->text(), expectedCount(1, 2));
}

void MainWindowShellTest::terminalSearchBarReportsNoResultsAndClosesWithEscape()
{
    TerminalPane pane;
    pane.resize(800, 500);
    pane.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pane));
    auto *view = pane.findChild<TerminalView *>();
    view->appendTerminalOutput(kSearchFixture);
    auto *input = pane.findChild<QLineEdit *>(QStringLiteral("terminalSearchInput"));
    auto *result = pane.findChild<QLabel *>(QStringLiteral("terminalSearchResult"));
    auto *previous = pane.findChild<QToolButton *>(QStringLiteral("terminalSearchPrevious"));
    auto *next = pane.findChild<QToolButton *>(QStringLiteral("terminalSearchNext"));

    pane.showSearchBar();
    QTest::keyClicks(input, QStringLiteral("beta"));
    QCOMPARE(currentMatchLine(view), QStringLiteral("beta"));

    QTest::keyClicks(input, QStringLiteral("zzz"));
    QCOMPARE(result->text(), QCoreApplication::translate("TerminalSearchBar", "No results"));
    QVERIFY(!previous->isEnabled() && !next->isEnabled());
    QVERIFY2(!view->textCursor().hasSelection(), "没有命中时不能残留上一次的选中");

    // 清空输入框即清空结果，不显示"无结果"。
    input->clear();
    QVERIFY(result->text().isEmpty());

    QTest::keyClicks(input, QStringLiteral("alpha"));
    QVERIFY(view->textCursor().hasSelection());
    QTest::keyClick(input, Qt::Key_Escape);
    QVERIFY(!pane.isSearchBarVisible());
    QVERIFY2(!view->textCursor().hasSelection(), "关闭查找栏必须清除命中选区");
    QCOMPARE(pane.window()->focusWidget(), view);

    // 再次打开保留上次的查找词并重新查找。
    pane.showSearchBar();
    QCOMPARE(input->text(), QStringLiteral("alpha"));
    QCOMPARE(input->selectedText(), QStringLiteral("alpha"));
    QCOMPARE(currentMatchLine(view), QStringLiteral("alpha three"));
}

void MainWindowShellTest::terminalSearchBarPrefillsSingleLineSelection()
{
    TerminalPane pane;
    pane.resize(800, 500);
    pane.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pane));
    auto *view = pane.findChild<TerminalView *>();
    view->appendTerminalOutput(kSearchFixture);
    auto *input = pane.findChild<QLineEdit *>(QStringLiteral("terminalSearchInput"));

    const QString plain = view->document()->toPlainText();
    QTextCursor selection(view->document());
    selection.setPosition(plain.indexOf(QStringLiteral("beta")));
    selection.setPosition(plain.indexOf(QStringLiteral("beta")) + 4, QTextCursor::KeepAnchor);
    view->setTextCursor(selection);
    pane.showSearchBar();
    QCOMPARE(input->text(), QStringLiteral("beta"));
    QCOMPARE(currentMatchLine(view), QStringLiteral("beta"));
    pane.hideSearchBar();

    // 跨行选区多半是想复制，不能覆盖上次的查找词。
    selection.setPosition(plain.indexOf(QStringLiteral("alpha one")));
    selection.setPosition(plain.indexOf(QStringLiteral("alpha two")), QTextCursor::KeepAnchor);
    view->setTextCursor(selection);
    pane.showSearchBar();
    QCOMPARE(input->text(), QStringLiteral("beta"));
}

void MainWindowShellTest::toggleFileManagerShortcutWorksFromTerminal()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);

    auto *action = window.findChild<QAction *>(QStringLiteral("ToggleFileManagerAction"));
    QVERIFY(action != nullptr);
    QVERIFY2(!action->associatedObjects().isEmpty(),
             "快捷键动作必须挂到菜单等控件上，否则 Qt 根本不会注册它的快捷键");

    auto *view = workspace->activePane()->findChild<TerminalView *>();
    QVERIFY(view != nullptr);
    view->setFocus();
    QTRY_VERIFY(view->hasFocus());
    QVERIFY(!workspace->isFileManagerVisible());

    // Qt::ControlModifier 在 macOS 上就是 Command，与默认绑定 Ctrl+Shift+O（⇧⌘O）一致。
    QTest::keyClick(view, Qt::Key_O, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY2(workspace->isFileManagerVisible(), "按快捷键后文件管理未展开");

    QTest::keyClick(view, Qt::Key_O, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_VERIFY2(!workspace->isFileManagerVisible(), "再次按快捷键后文件管理未收起");
}

void MainWindowShellTest::searchActionOpensEmbeddedBarInsteadOfDialog()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    TerminalPane *pane = workspace->activePane();

    QAction *searchAction = nullptr;
    for (QAction *action : window.findChildren<QAction *>()) {
        if (action->text() == QCoreApplication::translate("MainWindow", "Search Terminal Output")) {
            searchAction = action;
        }
    }
    QVERIFY(searchAction != nullptr);

    // 若仍弹出模态框，trigger() 会阻塞在其事件循环里；定时关掉它并记录，用例才能失败
    // 而不是挂起。
    bool modalShown = false;
    QTimer::singleShot(500, &window, [&modalShown]() {
        if (QWidget *modal = QApplication::activeModalWidget()) {
            modalShown = true;
            modal->close();
        }
    });
    searchAction->trigger();
    QTest::qWait(600);
    QVERIFY2(!modalShown, "查找不应再弹出模态输入框");
    QVERIFY(pane->isSearchBarVisible());
}

/** @brief 为依赖真实终端的测试选择首个可用环境。window 是已显示的主窗口，探测超时按测试失败处理。 */
static void launchFirstLocalTerminal(MainWindow &window)
{
    // 此用例依赖运行中的终端，需在开始页显式选择本地环境。
    auto *welcomePage = window.findChild<WelcomeWorkspaceWidget *>();
    QVERIFY(welcomePage);
    QTRY_VERIFY(!welcomePage->detectedLocalShells().isEmpty());
    emit welcomePage->localShellActivated(welcomePage->detectedLocalShells().first().id);
}

void MainWindowShellTest::draggingTerminalIntoSelectedTabCreatesWorkspace()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *tabBar = window.findChild<SessionTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && tabBar != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QCOMPARE(tabs->count(), 2);

    // 先选第一个标签作为接收目标，再把第二个标签拖入该页面内真正的 TerminalPane。
    // 测试故意不使用 QTabWidget 的泛化中心点，防止文件管理器、分隔条或其他中央空白
    // 被误判为终端会话落点；同时覆盖 QTabBar 的鼠标抓取与稳定标识反查。
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    QCOMPARE(tabs->currentIndex(), 0);
    auto *targetWorkspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(targetWorkspace != nullptr && targetWorkspace->activePane() != nullptr);
    auto *overlay = window.findChild<SessionTabDropOverlay *>(
        QStringLiteral("SessionTabDropOverlay"));
    QVERIFY(overlay != nullptr);
    QVERIFY2(overlay->isHidden(), "空闲时中央落点提示层必须隐藏");
    const auto dragGhostExists = [] {
        const QList<QWidget *> topLevels = QApplication::topLevelWidgets();
        return std::any_of(topLevels.cbegin(), topLevels.cend(), [](const QWidget *widget) {
            return widget->objectName() == QStringLiteral("SessionTabDragGhost");
        });
    };
    QSignalSpy dragStartedSpy(tabBar, &SessionTabBar::externalDragStarted);

    const QPoint sourceCenter = tabBar->tabRect(1).center();
    const QPoint terminalDropPoint = tabBar->mapFromGlobal(
        targetWorkspace->activePane()->mapToGlobal(targetWorkspace->activePane()->rect().center()));
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, sourceCenter);
    // 按下非当前标签不得立即换页；否则接收终端会从眼前消失，用户只能看到源终端。
    QCOMPARE(tabs->currentIndex(), 0);
    // 先稍微向下移动以跨过系统拖拽阈值，再进入终端面板中心，近似真实连续手势。
    QTest::mouseMove(tabBar, QPoint(sourceCenter.x(), tabBar->height() + 12), 40);
    QCOMPARE(tabs->currentIndex(), 0);
    QTest::mouseMove(tabBar, terminalDropPoint, 80);

    // 指针离开标签栏下沿即进入"拖出"手势：亮出跟随光标的浮动标签快照与中央落点提示层。
    QTRY_COMPARE(dragStartedSpy.count(), 1);
    QVERIFY2(dragGhostExists(), "拖出标签栏后必须存在跟随光标的浮动标签快照");
    QVERIFY2(!overlay->isHidden(), "拖出标签栏后中央落点提示层必须可见");

    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, terminalDropPoint);
    QTRY_VERIFY2(!dragGhostExists(), "释放后浮动标签快照必须销毁");
    QVERIFY2(overlay->isHidden(), "释放后中央落点提示层必须隐藏");

    QTRY_COMPARE(tabs->count(), 1);
    auto *group = qobject_cast<TerminalWorkspaceGroup *>(tabs->widget(0));
    QVERIFY2(group != nullptr, "合并后的顶层页面必须是多终端工作空间，而不是普通终端标签");
    QCOMPARE(group->terminals().size(), 2);
    QCOMPARE(tabBar->tabKind(0), SessionTabBar::TabKind::Workspace);
    QVERIFY(window.findChild<WorkspaceSidebarWidget *>(QStringLiteral("WorkspaceSidebar")) != nullptr);

    // 同一拖放语义也必须能通过“工作空间”侧栏向既有组追加终端，不能每两个
    // 终端又创建一个新组。先打开该侧栏，后续落点使用侧栏自身的真实全局几何。
    auto *navigationRail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(navigationRail != nullptr);
    QToolButton *workspacesNavigationButton = nullptr;
    const QList<QToolButton *> navigationButtons =
        navigationRail->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly);
    for (QToolButton *button : navigationButtons) {
        if (button->property("navButton").toBool()
            && button->accessibleName() == QStringLiteral("Workspaces")) {
            workspacesNavigationButton = button;
            break;
        }
    }
    QVERIFY(workspacesNavigationButton != nullptr);
    QTest::mouseClick(workspacesNavigationButton, Qt::LeftButton);
    auto *workspaceSidebar = window.findChild<WorkspaceSidebarWidget *>(
        QStringLiteral("WorkspaceSidebar"));
    QVERIFY(workspaceSidebar != nullptr && workspaceSidebar->isVisible());

    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QCOMPARE(tabs->count(), 2);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget *>(group));
    const QPoint appendedSourceCenter = tabBar->tabRect(1).center();
    const QPoint workspaceSidebarDropPoint = tabBar->mapFromGlobal(
        workspaceSidebar->mapToGlobal(workspaceSidebar->rect().center()));
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, appendedSourceCenter);
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget *>(group));
    QTest::mouseMove(tabBar,
                     QPoint(appendedSourceCenter.x(), tabBar->height() + 12),
                     40);
    QTest::mouseMove(tabBar, workspaceSidebarDropPoint, 80);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, workspaceSidebarDropPoint);
    QTRY_COMPARE(tabs->count(), 1);
    QCOMPARE(group->terminals().size(), 3);

    // 除了侧栏，既有工作空间中任一当前可见的终端页面也是合法接收区。再追加
    // 一个单终端并拖入活动成员的 TerminalPane，可防止未来只保留侧栏路径却破坏页面路径。
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QCOMPARE(tabs->count(), 2);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    TerminalWorkspace *activeGroupMember = group->activeTerminal();
    QVERIFY(activeGroupMember != nullptr && activeGroupMember->activePane() != nullptr);
    const QPoint fourthSourceCenter = tabBar->tabRect(1).center();
    const QPoint groupTerminalDropPoint = tabBar->mapFromGlobal(
        activeGroupMember->activePane()->mapToGlobal(
            activeGroupMember->activePane()->rect().center()));
    QVERIFY2(activeGroupMember->activePane()->isVisible(),
             "作为接收目标的工作空间终端必须当前可见");
    const QPoint reconstructedPanePoint = activeGroupMember->activePane()->mapFromGlobal(
        tabBar->mapToGlobal(groupTerminalDropPoint));
    QVERIFY2(activeGroupMember->activePane()->rect().contains(reconstructedPanePoint),
             "用标签栏局部坐标重建全局落点后必须仍命中目标 TerminalPane");
    QSignalSpy workspaceMergeSpy(tabBar, &SessionTabBar::workspaceMergeRequested);
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, fourthSourceCenter);
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget *>(group));
    QTest::mouseMove(tabBar,
                     QPoint(fourthSourceCenter.x(), tabBar->height() + 12),
                     40);
    QTest::mouseMove(tabBar, groupTerminalDropPoint, 80);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, groupTerminalDropPoint);
    QCOMPARE(workspaceMergeSpy.count(), 1);
    QTRY_COMPARE(tabs->count(), 1);
    QCOMPARE(group->terminals().size(), 4);
}

void MainWindowShellTest::droppingTerminalOnLowerHalfStacksWorkspaceVertically()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *tabBar = window.findChild<SessionTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && tabBar != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QCOMPARE(tabs->count(), 2);

    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    QCOMPARE(tabs->currentIndex(), 0);
    auto *targetWorkspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(targetWorkspace != nullptr && targetWorkspace->activePane() != nullptr);
    auto *overlay = window.findChild<SessionTabDropOverlay *>(
        QStringLiteral("SessionTabDropOverlay"));
    QVERIFY(overlay != nullptr);

    // 落点选在目标终端面板的下四分之一处：既落在真正的 TerminalPane 内（合并判定通过），
    // 又稳定命中中央落点提示层的“下半区”，因此新会话应叠在原会话下方（垂直排列）。
    const QRect paneRect = targetWorkspace->activePane()->rect();
    const QPoint paneLowerPoint(paneRect.center().x(),
                                paneRect.top() + paneRect.height() * 7 / 8);
    const QPoint sourceCenter = tabBar->tabRect(1).center();
    const QPoint lowerDropPoint = tabBar->mapFromGlobal(
        targetWorkspace->activePane()->mapToGlobal(paneLowerPoint));

    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, sourceCenter);
    QTest::mouseMove(tabBar, QPoint(sourceCenter.x(), tabBar->height() + 12), 40);
    QTest::mouseMove(tabBar, lowerDropPoint, 80);
    QTRY_VERIFY2(!overlay->isHidden(), "拖出标签栏后中央落点提示层必须可见");

    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, lowerDropPoint);
    QTRY_COMPARE(tabs->count(), 1);
    auto *group = qobject_cast<TerminalWorkspaceGroup *>(tabs->widget(0));
    QVERIFY(group != nullptr);
    QCOMPARE(group->terminals().size(), 2);

    // terminals() 按加入顺序返回 [目标, 源]；下半区落点应让“源”整体位于“目标”下方，
    // 而不是默认的左右等分。
    TerminalWorkspace *upper = group->terminals().at(0);
    TerminalWorkspace *lower = group->terminals().at(1);
    QVERIFY(upper->activePane() != nullptr && lower->activePane() != nullptr);
    const QRect upperGlobal(upper->activePane()->mapToGlobal(QPoint(0, 0)),
                            upper->activePane()->size());
    const QRect lowerGlobal(lower->activePane()->mapToGlobal(QPoint(0, 0)),
                            lower->activePane()->size());
    QVERIFY2(lowerGlobal.top() >= upperGlobal.bottom() - 4,
             "下半区落点必须把新会话垂直叠在原会话下方");
    QVERIFY2(std::abs(lowerGlobal.left() - upperGlobal.left()) < 4
                 && std::abs(lowerGlobal.right() - upperGlobal.right()) < 4,
             "垂直排列时两个终端应等宽对齐，而不是左右分栏");
}

void MainWindowShellTest::workspaceLayoutControlsRemoteFileAvailability()
{
    TerminalWorkspaceGroup group;
    auto *first = new TerminalWorkspace;
    auto *second = new TerminalWorkspace;
    group.addTerminal(first, QStringLiteral("one"));
    group.addTerminal(second, QStringLiteral("two"));

    auto *firstFileToggle = first->activePane()->findChild<QToolButton *>(
        QStringLiteral("terminalFileManagerToggle"));
    QVERIFY(firstFileToggle != nullptr);
    // 文件夹与广播按钮位于同一会话标题栏；尺寸、悬停/选中背景和指针应使用同一套规则。
    auto *broadcastToggle = first->findChild<QToolButton *>(QStringLiteral("workspaceBroadcastToggle"));
    QVERIFY(broadcastToggle != nullptr);
    QCOMPARE(firstFileToggle->iconSize(), broadcastToggle->iconSize());
    QCOMPARE(firstFileToggle->styleSheet(), broadcastToggle->styleSheet());
    QCOMPARE(firstFileToggle->cursor().shape(), broadcastToggle->cursor().shape());
    QVERIFY2(first->activePane()->findChild<QLabel *>(QStringLiteral("terminalSessionMeta")) == nullptr,
             "终端会话状态栏不再显示 UTF-8·列×行 字样");

    // 默认分屏模式：多块同时显示，所有文件管理器必须先收起、入口禁用并隐藏。
    QCOMPARE(group.layoutMode(), TerminalWorkspaceGroup::LayoutMode::Tiled);
    QVERIFY(!first->isFileManagerAllowed());
    QVERIFY(!second->isFileManagerAllowed());
    QVERIFY2(firstFileToggle->isHidden(), "分屏模式下文件管理按钮必须隐藏而不是灰显");
    first->setFileManagerVisible(true);
    QVERIFY(!first->isFileManagerVisible());

    group.setLayoutMode(TerminalWorkspaceGroup::LayoutMode::Switch);
    QVERIFY(first->isFileManagerAllowed());
    QVERIFY(second->isFileManagerAllowed());
    QVERIFY2(!firstFileToggle->isHidden(), "切换模式下文件管理按钮必须恢复显示");
    first->setFileManagerVisible(true);
    QVERIFY(first->isFileManagerVisible());

    group.setLayoutMode(TerminalWorkspaceGroup::LayoutMode::Tiled);
    QVERIFY(!first->isFileManagerAllowed());
    QVERIFY(!first->isFileManagerVisible());

    const QList<QWidget *> frames = group.findChildren<QWidget *>(
        QStringLiteral("WorkspaceTerminalFrame"));
    QCOMPARE(frames.size(), 2);
    QCOMPARE(std::count_if(frames.cbegin(), frames.cend(), [](QWidget *frame) {
        return frame->property("workspaceSelected").toBool();
    }), 1);
    group.setActiveTerminal(second);
    QCOMPARE(std::count_if(frames.cbegin(), frames.cend(), [](QWidget *frame) {
        return frame->property("workspaceSelected").toBool();
    }), 1);
    QVERIFY(std::any_of(frames.cbegin(), frames.cend(), [second](QWidget *frame) {
        return frame->property("workspaceSelected").toBool()
            && frame->isAncestorOf(second);
    }));

    const auto firstFrameIterator = std::find_if(
        frames.cbegin(), frames.cend(), [first](QWidget *frame) { return frame->isAncestorOf(first); });
    QVERIFY(firstFrameIterator != frames.cend());
    QWidget *firstFrame = *firstFrameIterator;
    QEvent enterEvent(QEvent::Enter);
    QCoreApplication::sendEvent(first, &enterEvent);
    QVERIFY2(firstFrame->property("workspaceHovered").toBool(),
             "鼠标进入未选中终端后必须进入虚线 Hover 状态");
}

void MainWindowShellTest::dockingTerminalBuildsRecursiveSplitterTree()
{
    TerminalWorkspaceGroup group;
    auto *a = new TerminalWorkspace;
    auto *b = new TerminalWorkspace;
    auto *c = new TerminalWorkspace;
    group.addTerminal(a, QStringLiteral("a"));
    group.addTerminal(b, QStringLiteral("b"));
    group.addTerminal(c, QStringLiteral("c"));

    auto *root = group.findChild<QSplitter *>(QStringLiteral("WorkspaceSplitRoot"));
    QVERIFY(root != nullptr);
    QCOMPARE(root->orientation(), Qt::Horizontal);
    QCOMPARE(root->count(), 3);

    const auto frameFor = [&group](TerminalWorkspace *terminal) -> QWidget * {
        const QList<QWidget *> frames = group.findChildren<QWidget *>(
            QStringLiteral("WorkspaceTerminalFrame"));
        const auto it = std::find_if(frames.cbegin(), frames.cend(), [terminal](QWidget *f) {
            return f->isAncestorOf(terminal) || f == terminal->parentWidget();
        });
        return it == frames.cend() ? nullptr : *it;
    };

    // 把 c 停靠到 a 的下方：a、c 进入一个新的垂直 QSplitter，a 在前。
    group.dockTerminal(c, a, TerminalWorkspaceGroup::DockEdge::Bottom);
    QWidget *frameA = frameFor(a);
    QWidget *frameC = frameFor(c);
    QVERIFY(frameA != nullptr && frameC != nullptr);
    auto *nested = qobject_cast<QSplitter *>(frameA->parentWidget());
    QVERIFY2(nested != nullptr && nested != root, "a 必须落进一个新的内层 QSplitter");
    QCOMPARE(nested->orientation(), Qt::Vertical);
    QCOMPARE(frameC->parentWidget(), nested);
    QCOMPARE(nested->indexOf(frameA), 0);
    QCOMPARE(nested->indexOf(frameC), 1);
    QCOMPARE(nested->objectName(), QStringLiteral("WorkspaceSplitNode"));
    QCOMPARE(root->orientation(), Qt::Horizontal);
    // 只数工作空间自己的分屏节点（终端面板内部各自也有一个无名 QSplitter）。
    QCOMPARE(group.findChildren<QSplitter *>(QStringLiteral("WorkspaceSplitNode")).size(), 1);

    // 抽走 c：只剩 a 的内层 splitter 必须被解包，a 直接回到根。
    QVERIFY(group.takeTerminal(c));
    QTRY_COMPARE(group.findChildren<QSplitter *>(QStringLiteral("WorkspaceSplitNode")).size(), 0);
    QCOMPARE(frameFor(a)->parentWidget(), root);
    QCOMPARE(root->count(), 2);

    delete c;
}

void MainWindowShellTest::draggingWorkspaceMemberToTitleBarDetachesIt()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *tabBar = window.findChild<SessionTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    auto *assistantStack = window.findChild<QStackedWidget *>(QStringLiteral("AiAssistantStack"));
    QVERIFY(tabs != nullptr && tabBar != nullptr && newTabButton != nullptr
            && assistantStack != nullptr);

    // 先用拖拽把两个终端合并成工作空间，再开一个普通标签：[工作空间, 终端]。
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QCOMPARE(tabs->count(), 2);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    auto *mergeTarget = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(mergeTarget != nullptr && mergeTarget->activePane() != nullptr);
    const QPoint mergeSource = tabBar->tabRect(1).center();
    const QPoint mergeDrop = tabBar->mapFromGlobal(mergeTarget->activePane()->mapToGlobal(
        mergeTarget->activePane()->rect().center()));
    QTest::mousePress(tabBar, Qt::LeftButton, Qt::NoModifier, mergeSource);
    QTest::mouseMove(tabBar, QPoint(mergeSource.x(), tabBar->height() + 12), 40);
    QTest::mouseMove(tabBar, mergeDrop, 80);
    QTest::mouseRelease(tabBar, Qt::LeftButton, Qt::NoModifier, mergeDrop);
    QTRY_COMPARE(tabs->count(), 1);
    QPointer<TerminalWorkspaceGroup> group = qobject_cast<TerminalWorkspaceGroup *>(tabs->widget(0));
    QVERIFY(group != nullptr);
    QCOMPARE(group->terminals().size(), 2);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    QCOMPARE(tabs->count(), 2);
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget *>(group.data()));
    QTest::qWait(30);

    // 拖动成员的会话状态栏到标题栏、最后一个标签右半部：插入竖线预告位置 2，松手后成员
    // 成为独立标签插在末尾，会话对象原样保留（不重建）。
    const auto dragHeaderTo = [](TerminalWorkspace *member, const QPoint &targetGlobal,
                                 const std::function<void()> &whileHovering) {
        auto *header = member->findChild<QWidget *>(QStringLiteral("terminalSessionStatusBar"));
        QVERIFY(header != nullptr && header->isVisible());
        QCursor::setPos(header->mapToGlobal(header->rect().center()));
        QTest::mousePress(header, Qt::LeftButton, Qt::NoModifier, header->rect().center());
        QTest::mouseMove(header, header->rect().center() + QPoint(0, 40));
        QTest::mouseMove(header, header->mapFromGlobal(targetGlobal));
        whileHovering();
        QTest::mouseRelease(header, Qt::LeftButton, Qt::NoModifier,
                            header->mapFromGlobal(targetGlobal));
    };

    QPointer<TerminalWorkspace> first = group->terminals().at(1);
    const QRect lastTab = tabBar->tabRect(1);
    const QPoint endOfBar = tabBar->mapToGlobal(QPoint(lastTab.right() - 4, lastTab.center().y()));
    dragHeaderTo(first, endOfBar, [tabBar]() {
        QCOMPARE(tabBar->dropInsertionIndex(), 2);
    });
    QCOMPARE(tabBar->dropInsertionIndex(), -1);
    QTRY_COMPARE(tabs->count(), 3);
    QVERIFY(!first.isNull());
    QCOMPARE(tabs->widget(2), static_cast<QWidget *>(first.data()));
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget *>(first.data()));
    QCOMPARE(tabBar->count(), 3);
    QCOMPARE(tabBar->currentIndex(), 2);
    QCOMPARE(tabBar->tabKind(2), SessionTabBar::TabKind::Terminal);
    QCOMPARE(assistantStack->count(), 3);
    QVERIFY(!group.isNull());
    QCOMPARE(group->terminals().size(), 1);
    QVERIFY2(!group->contains(first), "拖回标题栏的终端必须离开工作空间");
    QVERIFY2(first->isFileManagerAllowed(), "独立标签必须恢复远程文件管理入口");

    // 切换模式下拖出最后一个成员到最左侧：空工作空间整体关闭，终端成为第一个标签。
    QTest::mouseClick(tabBar, Qt::LeftButton, Qt::NoModifier, tabBar->tabRect(0).center());
    group->setLayoutMode(TerminalWorkspaceGroup::LayoutMode::Switch);
    QTest::qWait(30);
    QPointer<TerminalWorkspace> last = group->terminals().constFirst();
    const QPoint startOfBar = tabBar->mapToGlobal(
        QPoint(tabBar->tabRect(0).left() + 4, tabBar->tabRect(0).center().y()));
    dragHeaderTo(last, startOfBar, [tabBar]() {
        QCOMPARE(tabBar->dropInsertionIndex(), 0);
    });
    QTRY_VERIFY2(group.isNull(), "最后一个成员被拖走后工作空间标签必须关闭");
    QCOMPARE(tabs->count(), 3);
    QVERIFY(!last.isNull());
    QCOMPARE(tabs->widget(0), static_cast<QWidget *>(last.data()));
    QCOMPARE(tabs->currentWidget(), static_cast<QWidget *>(last.data()));
    QCOMPARE(tabBar->count(), 3);
    QCOMPARE(assistantStack->count(), 3);
    for (int i = 0; i < tabs->count(); ++i) {
        QVERIFY(qobject_cast<TerminalWorkspace *>(tabs->widget(i)) != nullptr);
    }
}

void MainWindowShellTest::draggingTerminalHeaderReDocksWithinWorkspace()
{
    TerminalWorkspaceGroup group;
    group.resize(1000, 700);
    group.show();
    QVERIFY(QTest::qWaitForWindowExposed(&group));
    auto *a = new TerminalWorkspace;
    auto *b = new TerminalWorkspace;
    group.addTerminal(a, QStringLiteral("a"));
    group.addTerminal(b, QStringLiteral("b"));
    QTest::qWait(30);

    auto *overlay = group.findChild<QWidget *>(QStringLiteral("WorkspaceDockOverlay"));
    QVERIFY(overlay != nullptr && overlay->isHidden());
    const auto dockGhostExists = [] {
        const QList<QWidget *> topLevels = QApplication::topLevelWidgets();
        return std::any_of(topLevels.cbegin(), topLevels.cend(), [](const QWidget *w) {
            return w->objectName() == QStringLiteral("WorkspaceDockDragGhost");
        });
    };

    auto *headerA = a->findChild<QWidget *>(QStringLiteral("terminalSessionStatusBar"));
    QVERIFY(headerA != nullptr);
    const QPoint pressGlobal = headerA->mapToGlobal(headerA->rect().center());
    const QPoint overBGlobal = b->mapToGlobal(b->rect().center());

    QCursor::setPos(pressGlobal);
    QTest::mousePress(headerA, Qt::LeftButton, Qt::NoModifier, headerA->rect().center());
    // 分几步移动跨过拖拽阈值并进入 b：位置以 headerA 为参照，允许越界为负/超出。
    QTest::mouseMove(headerA, headerA->rect().center() + QPoint(0, 40));
    QTest::mouseMove(headerA, headerA->mapFromGlobal(overBGlobal));

    QTRY_VERIFY2(dockGhostExists(), "拖动会话状态栏必须出现跟随光标的浮动快照");
    QTRY_VERIFY2(!overlay->isHidden(), "拖动会话状态栏必须显示落点高亮层");

    QTest::mouseRelease(headerA, Qt::LeftButton, Qt::NoModifier,
                        headerA->mapFromGlobal(overBGlobal));
    QTRY_VERIFY2(!dockGhostExists(), "松手后浮动快照必须销毁");
    QVERIFY2(overlay->isHidden(), "松手后落点高亮层必须隐藏");
}

void MainWindowShellTest::externalDropHintResolvesToDockTarget()
{
    TerminalWorkspaceGroup group;
    group.resize(1000, 700);
    group.show();
    QVERIFY(QTest::qWaitForWindowExposed(&group));
    auto *a = new TerminalWorkspace;
    auto *b = new TerminalWorkspace;
    group.addTerminal(a, QStringLiteral("a"));
    group.addTerminal(b, QStringLiteral("b"));
    QTest::qWait(30);

    auto *overlay = group.findChild<QWidget *>(QStringLiteral("WorkspaceDockOverlay"));
    QVERIFY(overlay != nullptr && overlay->isHidden());

    group.beginExternalDropHint();
    QVERIFY2(!overlay->isHidden(), "外部拖入预览必须亮出落点高亮层");

    // 指向 a 的右半区（远离中心，确保是水平方向）。
    const QPoint rightOfA =
        a->mapToGlobal(QPoint(a->width() * 9 / 10, a->height() / 2));
    group.updateExternalDropHint(rightOfA);
    group.endExternalDropHint();
    QVERIFY2(overlay->isHidden(), "松手后落点高亮层必须隐藏");

    TerminalWorkspace *target = nullptr;
    TerminalWorkspaceGroup::DockEdge edge{};
    QVERIFY(group.consumeExternalDropTarget(&target, &edge));
    QCOMPARE(target, a);
    QCOMPARE(edge, TerminalWorkspaceGroup::DockEdge::Right);
    // 命中结果只能取一次。
    QVERIFY(!group.consumeExternalDropTarget(&target, &edge));
}

void MainWindowShellTest::workspaceMemberHeaderControls()
{
    TerminalWorkspaceGroup group;
    auto *a = new TerminalWorkspace;
    auto *b = new TerminalWorkspace;
    group.addTerminal(a, QStringLiteral("a"));
    group.addTerminal(b, QStringLiteral("b"));

    const auto controlsOf = [](TerminalWorkspace *w) {
        return std::make_tuple(
            w->activePane()->findChild<QToolButton *>(QStringLiteral("workspaceBroadcastToggle")),
            w->activePane()->findChild<QToolButton *>(QStringLiteral("workspaceModeToggle")),
            w->activePane()->findChild<QToolButton *>(QStringLiteral("workspaceMemberClose")));
    };
    auto [bcA, modeA, closeA] = controlsOf(a);
    auto [bcB, modeB, closeB] = controlsOf(b);
    QVERIFY(bcA && modeA && closeA && bcB && modeB && closeB);
    QVERIFY(bcA->isCheckable() && !modeA->isCheckable() && !closeA->isCheckable());

    // 广播开关整体同步：在 a 上打开，b 的按钮也应变为选中，组状态为 true。
    QVERIFY(!group.isBroadcastEnabled());
    bcA->setChecked(true);
    QVERIFY(group.isBroadcastEnabled());
    QVERIFY(bcB->isChecked());
    bcB->setChecked(false);
    QVERIFY(!group.isBroadcastEnabled());
    QVERIFY(!bcA->isChecked());

    // 布局切换按钮等价于侧栏开关。
    QCOMPARE(group.layoutMode(), TerminalWorkspaceGroup::LayoutMode::Tiled);
    modeA->click();
    QCOMPARE(group.layoutMode(), TerminalWorkspaceGroup::LayoutMode::Switch);

    // 关闭按钮走 TerminalWorkspace::closeRequested。
    QSignalSpy closeSpy(b, &TerminalWorkspace::closeRequested);
    closeB->click();
    QCOMPARE(closeSpy.count(), 1);

    // 分屏（组成员）模式必须放宽面板最小宽度，否则多块并列时递归分屏树的最小总宽超过
    // 工作空间可用宽度，QSplitter 只能向右溢出，把最右那块连同右上角按钮挤出可视区。
    modeA->click(); // 回到分屏
    QCOMPARE(group.layoutMode(), TerminalWorkspaceGroup::LayoutMode::Tiled);
    QVERIFY2(a->activePane()->minimumWidth() <= 200,
             "分屏组成员的最小宽度必须放宽，避免多块并列时溢出裁切");
    group.setLayoutMode(TerminalWorkspaceGroup::LayoutMode::Switch);
    QVERIFY2(a->activePane()->minimumWidth() >= 360,
             "切换模式单块显示，最小宽度恢复到 360");

    // 从组里摘除后，标题栏按钮与广播接线都要清掉（终端会作为独立标签继续存在）。
    QVERIFY(group.takeTerminal(a));
    QTRY_VERIFY(a->activePane()->findChild<QToolButton *>(
                    QStringLiteral("workspaceBroadcastToggle")) == nullptr);
    delete a;
    delete b;
}

void MainWindowShellTest::workspaceSidebarListsMembersNumbersDuplicatesAndCloses()
{
    TerminalWorkspaceGroup group;
    auto *a = new TerminalWorkspace;
    auto *b = new TerminalWorkspace;
    auto *c = new TerminalWorkspace;
    group.addTerminal(a, QStringLiteral("host-a"));
    group.addTerminal(b, QStringLiteral("8.148.83.73"));
    group.addTerminal(c, QStringLiteral("8.148.83.73"));

    WorkspaceSidebarWidget sidebar;
    sidebar.setWorkspace(&group);

    auto *list = sidebar.findChild<QListWidget *>(QStringLiteral("WorkspaceTerminalThumbnails"));
    QVERIFY(list != nullptr);
    QCOMPARE(list->count(), 3);

    // 同一主机开了多个终端时，所有同名行都带序号；唯一名称保持原样（与 Termius 一致）。
    QCOMPARE(list->item(0)->text(), QStringLiteral("host-a"));
    QCOMPARE(list->item(1)->text(), QStringLiteral("8.148.83.73 (1)"));
    QCOMPARE(list->item(2)->text(), QStringLiteral("8.148.83.73 (2)"));

    auto *title = sidebar.findChild<QLabel *>(QStringLiteral("WorkspaceSidebarTitle"));
    QVERIFY(title != nullptr);
    QVERIFY2(title->text().contains(QStringLiteral("3")), "标题需要显示成员数量");

    // setMemberRows 下发的副标题与连接状态写入自定义数据角色，供委托绘制。
    QList<WorkspaceSidebarRow> rows;
    for (int index = 0; index < 3; ++index) {
        WorkspaceSidebarRow row;
        row.title = group.terminalTitle(group.terminals().at(index));
        row.subtitle = QStringLiteral("ssh, root");
        row.connectionState = 2;
        rows.append(row);
    }
    sidebar.setMemberRows(rows);
    QCOMPARE(list->item(1)->data(Qt::UserRole + 1).toString(), QStringLiteral("ssh, root"));
    QCOMPARE(list->item(1)->data(Qt::UserRole + 3).toInt(), 2);

    // 点选某行 → 组的活动终端跟随。
    list->setCurrentRow(2);
    QCOMPARE(group.activeTerminal(), c);

    // 关闭按钮：委托在关闭命中矩形上收到释放事件时，通过侧栏发出 closeTerminalRequested。
    QSignalSpy closeSpy(&sidebar, &WorkspaceSidebarWidget::closeTerminalRequested);
    QAbstractItemDelegate *delegate = list->itemDelegate();
    QVERIFY(delegate != nullptr);
    QStyleOptionViewItem option;
    option.rect = QRect(0, 54, 320, 54);
    const QModelIndex rowIndex = list->model()->index(1, 0);
    const QPointF hit(option.rect.left() + 12, option.rect.center().y());
    QMouseEvent press(QEvent::MouseButtonPress, hit, hit,
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, hit, hit,
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    delegate->editorEvent(&press, list->model(), option, rowIndex);
    delegate->editorEvent(&release, list->model(), option, rowIndex);
    QCOMPARE(closeSpy.count(), 1);
    QCOMPARE(closeSpy.first().first().value<TerminalWorkspace *>(), b);

    delete a;
    delete b;
    delete c;
}

void MainWindowShellTest::macTitleRowExtendsIntoNativeTitleBar()
{
#ifdef Q_OS_MACOS
    // 0.3.3/0.3.4 的 DMG 用 Qt 6.8.3 构建，这两个标志被版本宏静默跳过：系统标题栏重新出现，
    // 侧栏开关与新建按钮整体掉到交通灯下方一行。标志必须在原生窗口创建前设置，构造后即可检查。
    MainWindow window(m_database, m_vault);
    QVERIFY2(window.windowFlags().testFlag(Qt::ExpandedClientAreaHint),
             "macOS 客户区必须扩展到标题栏，标题行才能与交通灯同处一行");
    QVERIFY2(window.windowFlags().testFlag(Qt::NoTitleBarBackgroundHint),
             "macOS 必须去掉系统标题栏背景，否则顶部残留一条系统色带");
    QVERIFY2(!window.testAttribute(Qt::WA_ContentsMarginsRespectsSafeArea),
             "布局避让安全区会把标题行重新推到交通灯下方");
#else
    QSKIP("交通灯与原生标题栏只存在于 macOS");
#endif
}

void MainWindowShellTest::desktopPlatformsUseProductTitleAndCustomWindowControls()
{
#ifdef Q_OS_MACOS
    // macOS 菜单由系统屏幕菜单栏承载，窗口控制继续使用原生交通灯；本用例只约束需要自绘
    // 标题栏的桌面平台，避免把 Cocoa 的正确原生行为误判为缺少窗口内控件。
    QVERIFY(true);
#else
    MainWindow window(m_database, m_vault);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    QWidget *chrome = window.findChild<QWidget *>(QStringLiteral("WindowChrome"));
    auto *menuModel = window.findChild<QMenuBar *>(QStringLiteral("ApplicationMenuModel"));
    auto *productName = window.findChild<QLabel *>(QStringLiteral("WindowProductName"));
    auto *tabs = window.findChild<QTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *minimizeButton = window.findChild<QToolButton *>(
        QStringLiteral("WindowMinimizeButton"));
    auto *maximizeButton = window.findChild<QToolButton *>(
        QStringLiteral("WindowMaximizeButton"));
    auto *closeButton = window.findChild<QToolButton *>(QStringLiteral("WindowCloseButton"));

    QVERIFY(chrome != nullptr && menuModel != nullptr && productName != nullptr && tabs != nullptr);
    QVERIFY(minimizeButton != nullptr && maximizeButton != nullptr && closeButton != nullptr);
    QVERIFY2(window.windowFlags().testFlag(Qt::FramelessWindowHint),
             "Windows/Linux 必须移除独立系统标题栏，避免标签栏下方再出现第二层标题");
    QVERIFY2(window.findChild<QMenuBar *>(QStringLiteral("WindowMenuBar")) == nullptr,
             "Windows/Linux 标题栏不能继续显示传统平铺菜单");
    QCOMPARE(productName->parentWidget(), chrome);
    QCOMPARE(productName->text(), QStringLiteral("Shellium"));
    QVERIFY(productName->isVisible());
    QCOMPARE(tabs->parentWidget(), chrome);
    QCOMPARE(minimizeButton->parentWidget(), chrome);
    QCOMPARE(maximizeButton->parentWidget(), chrome);
    QCOMPARE(closeButton->parentWidget(), chrome);
    QVERIFY2(!menuModel->isVisible(), "菜单模型只保留动作关系，不能占据标题栏空间");
    QCOMPARE(menuModel->actions().size(), 5);
#endif
}

void MainWindowShellTest::manualRecoveryCloseKeyClosesTheTab()
{
    MainWindow window(m_database, m_vault);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    QCOMPARE(tabs->count(), 1);

    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    TerminalPane *pane = workspace->activePane();
    ConnectionTarget target;
    target.host = QStringLiteral("198.51.100.7");
    target.port = 22;
    target.username = QStringLiteral("root");
    pane->beginManualRecovery(target, QStringLiteral("自动重连已达到 3 次上限"));

    auto *view = pane->findChild<TerminalView *>();
    QVERIFY(view != nullptr);
    QTest::keyClick(view, Qt::Key_X);

    // 关闭最后一个标签不再被拒绝：窗口回到品牌空态页，这与启动时的状态完全一致。
    QTRY_COMPARE(tabs->count(), 0);
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("WorkspaceStack"));
    auto *placeholder = window.findChild<QWidget *>(QStringLiteral("WorkspacePlaceholder"));
    QCOMPARE(stack->currentWidget(), placeholder);
}

void MainWindowShellTest::destroyingWindowWithOpenTabsIsSafe()
{
    auto *window = new MainWindow(m_database, m_vault);
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window));
    auto *newTabButton = window->findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    auto *tabs = window->findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    QCOMPARE(tabs->count(), 1);

    // 关闭窗口时终端面板作为子控件被删除，它们发出的 destroyed 会回调主窗口的槽——而此时
    // 主窗口自己的连接历史哈希已经析构。用例本身不做断言：一旦回调重新访问已释放的成员，
    // 进程会在这里直接中止。
    delete window;
    QVERIFY(true);
}

void MainWindowShellTest::emptyStateKeepsNewTabButtonNextToTheTitleIdentity()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(newTabButton != nullptr);
    QWidget *chrome = newTabButton->parentWidget();
    QToolButton *sidebarButton = nullptr;
    for (QToolButton *candidate : chrome->findChildren<QToolButton *>()) {
        if (candidate->property("chromeRole").toString() == QStringLiteral("sidebar")) {
            sidebarButton = candidate;
        }
    }
    QVERIFY(sidebarButton != nullptr);

    const int sidebarRight = sidebarButton->geometry().right();
    const int buttonLeft = newTabButton->geometry().left();
#ifdef Q_OS_MACOS
    // macOS 没有窗口内产品名，空态标签入口仍应紧跟交通灯留白后的侧栏按钮。
    QVERIFY2(buttonLeft - sidebarRight < 24,
             qPrintable(QStringLiteral("空态下新建按钮与侧栏开关之间空出 %1 像素")
                            .arg(buttonLeft - sidebarRight)));
#else
    // Windows/Linux 按参考样式依次显示“侧栏按钮 → Shellium → 新建标签”。分别约束两段
    // 间距，既允许产品名占据合理宽度，也防止任一布局项被伸缩项推离形成大片空白。
    auto *productName = window.findChild<QLabel *>(QStringLiteral("WindowProductName"));
    QVERIFY(productName != nullptr);
    const int productLeft = productName->geometry().left();
    const int productRight = productName->geometry().right();
    QVERIFY2(productLeft - sidebarRight < 24,
             "产品名称必须紧跟在侧栏按钮右侧");
    QVERIFY2(buttonLeft - productRight < 24,
             "空态下新建按钮必须紧跟在 Shellium 产品名称右侧");
#endif
}

void MainWindowShellTest::sidebarDensityPersistsAndRestores()
{
    QString error;
    QVERIFY(m_database->setSetting(QStringLiteral("layout/sidebar_compact"),
                                   QStringLiteral("relaxed"), &error));
    QVERIFY(m_database->setIntSetting(QStringLiteral("layout/sidebar_width"), 360, &error));
    QVERIFY(m_database->setIntSetting(QStringLiteral("layout/sidebar_width_compact"), 260, &error));
    {
        MainWindow window(m_database, m_vault);
        window.resize(1400, 800);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto *compact = window.findChild<QAction *>(QStringLiteral("CompactSidebarAction"));
        auto *relaxed = window.findChild<QAction *>(QStringLiteral("RelaxedSidebarAction"));
        auto *minimal = window.findChild<QAction *>(QStringLiteral("MinimalSidebarAction"));
        auto *panel = window.findChild<QWidget *>(QStringLiteral("SidebarPanel"));
        auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
        auto *tree = window.findChild<QTreeWidget *>(QStringLiteral("HostTree"));
        QVERIFY(compact && relaxed && minimal && panel && rail && tree);
        QVERIFY(relaxed->isChecked());
        // 让设置页保持打开，检验菜单与设置使用同一个服务，两个方向都应即时同步。
        auto *service = window.findChild<TerminalSettingsService *>();
        QVERIFY(service != nullptr);
        SettingsDialog settingsDialog(service);
        auto *selector = settingsDialog.findChild<SegmentedControl *>(QStringLiteral("sidebarDensitySelector"));
        QVERIFY(selector != nullptr);
        const int relaxedWidth = panel->width();
        compact->trigger();
        QCoreApplication::processEvents();
        QVERIFY(compact->isChecked());
        QCOMPARE(selector->currentData(), 1);
        QVERIFY(!relaxed->isChecked());
        QVERIFY(panel->width() < relaxedWidth);
        QCOMPARE(rail->width(), 56);
        QCOMPARE(tree->indentation(), 24);

        // 精简是第三档：导航栏尺寸和紧凑一样，但主机树缩进要比紧凑更紧。
        minimal->trigger();
        QCoreApplication::processEvents();
        QVERIFY(minimal->isChecked());
        QCOMPARE(selector->currentData(), 2);
        QCOMPARE(rail->width(), 56);
        QVERIFY(tree->indentation() < 24);

        // 来回切换应恢复用户此前实际宽度，不能把像素值当成比例反复缩放。
        selector->setCurrentData(0);
        QCoreApplication::processEvents();
        QVERIFY(relaxed->isChecked());
        QCOMPARE(panel->width(), relaxedWidth);
        compact->trigger();
        QCOMPARE(m_database->setting(QStringLiteral("layout/sidebar_compact")).value_or(QString()),
                 QStringLiteral("compact"));
    }
    // 复用测试数据库模拟重启，检验真实设置读取，而不是只检查内存布尔变量。
    MainWindow restarted(m_database, m_vault);
    auto *compact = restarted.findChild<QAction *>(QStringLiteral("CompactSidebarAction"));
    auto *relaxed = restarted.findChild<QAction *>(QStringLiteral("RelaxedSidebarAction"));
    auto *tree = restarted.findChild<QTreeWidget *>(QStringLiteral("HostTree"));
    QVERIFY(compact && relaxed && tree);
    QVERIFY(compact->isChecked());
    QCOMPARE(tree->indentation(), 24);
    relaxed->trigger();
    QCOMPARE(tree->indentation(), 32);
    QCOMPARE(m_database->setting(QStringLiteral("layout/sidebar_compact")).value_or(QString()),
             QStringLiteral("relaxed"));
}

void MainWindowShellTest::workspacesNavigationButtonFollowsHosts()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    QToolButton *hostsButton = nullptr;
    QToolButton *workspacesButton = nullptr;
    QToolButton *productivityButton = nullptr;
    for (QToolButton *button : rail->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (!button->property("navButton").toBool()) {
            continue;
        }
        if (button->accessibleName() == QStringLiteral("Hosts")) {
            hostsButton = button;
        } else if (button->accessibleName() == QStringLiteral("Workspaces")) {
            workspacesButton = button;
        } else if (button->accessibleName() == QStringLiteral("Productivity")) {
            productivityButton = button;
        }
    }
    QVERIFY(hostsButton != nullptr && workspacesButton != nullptr && productivityButton != nullptr);
    QVERIFY2(workspacesButton->geometry().top() > hostsButton->geometry().top(),
             "工作空间入口必须位于主机入口下方");
    QVERIFY2(workspacesButton->geometry().bottom() < productivityButton->geometry().top(),
             "工作空间入口必须位于效率工具入口之前");

    // 视觉顺序变化不应改变稳定页面索引；点击后仍打开工作空间页并高亮对应按钮。
    QTest::mouseClick(workspacesButton, Qt::LeftButton);
    QVERIFY(workspacesButton->isChecked());
    QVERIFY(!hostsButton->isChecked());
}

namespace {

/** @brief 按无障碍名称在导航轨中查找页面按钮。 */
QToolButton *navigationButtonNamed(QWidget *rail, const QString &name)
{
    for (QToolButton *button :
         rail->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (button->property("navButton").toBool() && button->accessibleName() == name) {
            return button;
        }
    }
    return nullptr;
}

} // namespace

void MainWindowShellTest::clickingActiveNavigationButtonTogglesSidebar()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    auto *panel = window.findChild<QWidget *>(QStringLiteral("SidebarPanel"));
    QVERIFY(rail != nullptr && panel != nullptr);
    QToolButton *hostsButton = navigationButtonNamed(rail, QStringLiteral("Hosts"));
    QToolButton *productivityButton = navigationButtonNamed(rail, QStringLiteral("Productivity"));
    QVERIFY(hostsButton != nullptr && productivityButton != nullptr);
    QVERIFY(hostsButton->isChecked());
    QTRY_VERIFY(panel->isVisible());

    // 点击当前已选中的"主机"：侧栏收起，但按钮保持选中，表示再点可展开同一页。
    QTest::mouseClick(hostsButton, Qt::LeftButton);
    QTRY_VERIFY2_WITH_TIMEOUT(!panel->isVisible(), "再次点击已选中的导航按钮应收起侧栏", 2000);
    QVERIFY(hostsButton->isChecked());

    QTest::mouseClick(hostsButton, Qt::LeftButton);
    QTRY_VERIFY2_WITH_TIMEOUT(panel->isVisible() && panel->width() > 100,
                              "侧栏收起后再点同一按钮应重新展开", 2000);

    // 点击另一个页面只切页，不能收起侧栏。
    QTest::mouseClick(productivityButton, Qt::LeftButton);
    QVERIFY(productivityButton->isChecked());
    QTest::qWait(400);
    QVERIFY2(panel->isVisible(), "切换到其他页面不应收起侧栏");
}

void MainWindowShellTest::activeNavigationButtonChangesBackgroundOnHover()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    QToolButton *hostsButton = navigationButtonNamed(rail, QStringLiteral("Hosts"));
    QVERIFY(hostsButton != nullptr && hostsButton->isChecked());

    // 取按钮左缘中部：位于圆角背景内，又避开中央的图标笔画。
    const auto backgroundAt = [hostsButton]() {
        return hostsButton->grab().toImage().pixelColor(
            QPoint(3, hostsButton->height() / 2) * hostsButton->devicePixelRatioF());
    };
    hostsButton->setAttribute(Qt::WA_UnderMouse, false);
    const QColor idle = backgroundAt();
    hostsButton->setAttribute(Qt::WA_UnderMouse, true);
    const QColor hovered = backgroundAt();
    hostsButton->setAttribute(Qt::WA_UnderMouse, false);
    QVERIFY2(idle != hovered,
             qPrintable(QStringLiteral("选中的导航按钮悬停前后背景色相同：%1")
                            .arg(idle.name())));
}

void MainWindowShellTest::tabSwitcherAppearsOnOverflowAndSwitchesTabs()
{
    MainWindow window(m_database, m_vault);
    window.resize(900, 700);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *tabBar = window.findChild<SessionTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    auto *switcherButton =
        window.findChild<QToolButton *>(QStringLiteral("TitleTabSwitcherButton"));
    QVERIFY(tabs != nullptr && tabBar != nullptr && newTabButton != nullptr
            && switcherButton != nullptr);
    QVERIFY2(switcherButton->isHidden(), "没有标签时不应显示标签列表按钮");

    QTest::mouseClick(newTabButton, Qt::LeftButton);
    QTest::qWait(100);
    QVERIFY2(switcherButton->isHidden(), "标签未溢出时不应显示标签列表按钮");

    for (int attempt = 0; attempt < 30 && switcherButton->isHidden(); ++attempt) {
        QTest::mouseClick(newTabButton, Qt::LeftButton);
        QTest::qWait(60);
    }
    QTRY_VERIFY2(switcherButton->isVisible(), "标签溢出后应显示标签列表按钮");
    const int tabCount = tabs->count();
    QVERIFY(tabCount > 2);
    // 按钮紧贴在"+"左侧。
    QVERIFY(switcherButton->geometry().right() < newTabButton->geometry().left());
    QVERIFY(newTabButton->geometry().left() - switcherButton->geometry().right() <= 12);
    QCOMPARE(tabs->currentIndex(), tabCount - 1);

    QTest::mouseClick(switcherButton, Qt::LeftButton);
    auto *popup = window.findChild<QuickCommandPopup *>(QStringLiteral("QuickCommandPopup"));
    QVERIFY2(popup != nullptr && popup->isVisible(), "点击标签列表按钮应弹出浮层");
    QCOMPARE(popup->mode(), QuickCommandPopup::Mode::Tabs);
    QCOMPARE(popup->visibleCount(), tabCount);
    QCOMPARE(popup->visibleTitleAt(0), tabs->tabText(0));
    QCOMPARE(popup->currentVisiblePosition(), tabCount - 1);

    // Cmd+1（其他平台 Ctrl+1）切到第一个标签，标题栏镜像同步。
    auto *search = popup->findChild<QLineEdit *>(QStringLiteral("QuickCommandSearch"));
    QVERIFY(search != nullptr);
    QTest::keyClick(search, Qt::Key_1, Qt::ControlModifier);
    QVERIFY(!popup->isVisible());
    QCOMPARE(tabs->currentIndex(), 0);
    QCOMPARE(tabBar->currentIndex(), 0);

    // 再次打开时初始选中的是新的当前标签；方向键加回车也能切换。
    QTest::mouseClick(switcherButton, Qt::LeftButton);
    QVERIFY(popup->isVisible());
    QCOMPARE(popup->currentVisiblePosition(), 0);
    QTest::keyClick(search, Qt::Key_Down);
    QTest::keyClick(search, Qt::Key_Down);
    QTest::keyClick(search, Qt::Key_Return);
    QVERIFY(!popup->isVisible());
    QCOMPARE(tabs->currentIndex(), 2);

    // 关到不再溢出，按钮随之隐藏。
    while (tabs->count() > 1) {
        emit tabBar->tabCloseRequested(tabs->count() - 1);
        QTest::qWait(30);
    }
    QTRY_VERIFY2(switcherButton->isHidden(), "标签不再溢出后应隐藏标签列表按钮");
}

void MainWindowShellTest::menuActionShortcutsFireFromMainWindow()
{
    // Windows/Linux 的菜单模型是隐藏的 QMenuBar；动作若只挂在那里，Qt 会认为快捷键上下文
    // 不成立而整组失效。这里直接按键验证菜单动作必须同时挂到主窗口。
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    for (const QString &name : {QStringLiteral("CommandPaletteAction"),
                                QStringLiteral("QuickHistoryAction")}) {
        auto *action = window.findChild<QAction *>(name);
        QVERIFY2(action != nullptr, qPrintable(name));
        QVERIFY2(!action->shortcut().isEmpty(), qPrintable(name));
        QSignalSpy triggered(action, &QAction::triggered);
        QTest::keySequence(&window, action->shortcut());
        // 命令面板会弹出一层；offscreen 插件不能 grab 键盘，关闭后必须再激活主窗口，
        // 否则紧接着的历史快捷键会落到已经关掉的弹出层上。
        QTRY_VERIFY2(triggered.count() == 1, qPrintable(name + QStringLiteral(" 快捷键未触发")));
        while (QWidget *popup = QApplication::activePopupWidget()) {
            popup->close();
        }
        while (QWidget *modal = QApplication::activeModalWidget()) {
            modal->close();
        }
        window.activateWindow();
        QApplication::processEvents();
    }
}

void MainWindowShellTest::quickSnippetAndHistoryShortcutsRunOnCurrentTerminal()
{
    const QString command = QStringLiteral("echo shellium-quick-snippet-%1")
                                .arg(QDateTime::currentMSecsSinceEpoch());
    SnippetRecord snippet;
    snippet.id = QStringLiteral("quick-popup-snippet");
    snippet.kind = SnippetNodeKind::Snippet;
    snippet.name = QStringLiteral("快速片段");
    snippet.command = command;
    snippet.sortOrder = -1000; // 排在其他用例可能留下的片段之前，确保它是数字 1。
    QString error;
    QVERIFY2(m_database->saveSnippet(snippet, &error), qPrintable(error));

    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    TerminalPane *pane = workspace->activePane();
    QTRY_VERIFY_WITH_TIMEOUT(pane->isConnected(), 8000);
    auto *view = pane->findChild<TerminalView *>();
    QVERIFY(view != nullptr);
    view->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    const QKeySequence snippetsShortcut =
        TerminalSettings::defaultShortcuts().value(QStringLiteral("snippets.quick"));
    const QKeySequence historyShortcut =
        TerminalSettings::defaultShortcuts().value(QStringLiteral("history.quick"));
    QVERIFY(!snippetsShortcut.isEmpty() && !historyShortcut.isEmpty());
#if defined(Q_OS_MACOS)
    QCOMPARE(snippetsShortcut, QKeySequence(QStringLiteral("Ctrl+K")));
    QCOMPARE(historyShortcut, QKeySequence(QStringLiteral("Ctrl+J")));
#else
    QCOMPARE(snippetsShortcut, QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    QCOMPARE(historyShortcut, QKeySequence(QStringLiteral("Ctrl+Shift+J")));
#endif

    QTest::keySequence(view, snippetsShortcut);
    auto *popup = window.findChild<QuickCommandPopup *>(QStringLiteral("QuickCommandPopup"));
    QVERIFY2(popup != nullptr && popup->isVisible(), "片段快捷键没有弹出面板");
    QCOMPARE(popup->mode(), QuickCommandPopup::Mode::Snippets);
    QCOMPARE(popup->visibleCommandAt(0), command);
    // 面板以终端为参照水平居中，侧栏展开时也不能偏到终端左侧。
    const int paneCenterX = pane->mapToGlobal(pane->rect().center()).x();
    QVERIFY2(qAbs(popup->geometry().center().x() - paneCenterX) <= 2,
             "快速面板没有在终端上方水平居中");
    auto *search = popup->findChild<QLineEdit *>(QStringLiteral("QuickCommandSearch"));
    QVERIFY(search != nullptr);
    QTest::keyClick(search, Qt::Key_1, Qt::ControlModifier);
    QVERIFY(!popup->isVisible());

    // 命令真的进了这个终端：写入了本地 Shell 的历史，且输出出现在屏幕上。
    QTRY_VERIFY_WITH_TIMEOUT(
        [&]() {
            const QList<CommandHistoryEntry> history =
                m_database->recentCommands(QString(), 5);
            return !history.isEmpty() && history.constFirst().command == command;
        }(),
        8000);

    view->setFocus();
    QTest::keySequence(view, historyShortcut);
    QVERIFY2(popup->isVisible(), "历史快捷键没有弹出面板");
    QCOMPARE(popup->mode(), QuickCommandPopup::Mode::History);
    // 默认展示跨主机历史，Tab 切到当前主机（本地 Shell）后刚执行的命令仍在第一行。
    QCOMPARE(popup->historyScope(), QuickCommandPopup::HistoryScope::AllHosts);
    QCOMPARE(popup->visibleCommandAt(0), command);
    QTest::keyClick(search, Qt::Key_Tab);
    QCOMPARE(popup->historyScope(), QuickCommandPopup::HistoryScope::CurrentHost);
    QCOMPARE(popup->visibleCommandAt(0), command);
    QTest::keyClick(search, Qt::Key_Escape);
    QVERIFY(!popup->isVisible());

    m_database->removeSnippet(snippet.id);
}


namespace {

/**
 * @brief 取组合输入框外框左边缘垂直居中处的像素色，即描边颜色。
 * @param frame 已显示的外框控件。
 */
QColor leftBorderColor(QWidget *frame)
{
    const QImage image = frame->grab().toImage();
    return image.pixelColor(0, image.height() / 2);
}

/** @brief 两种颜色的 RGB 欧氏距离，用来容忍抗锯齿带来的轻微色差。 */
double colorDistance(const QColor &left, const QColor &right)
{
    const double red = left.red() - right.red();
    const double green = left.green() - right.green();
    const double blue = left.blue() - right.blue();
    return std::sqrt(red * red + green * green + blue * blue);
}

} // namespace

void MainWindowShellTest::compositeSearchBarsHighlightBorderOnFocus()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    const QColor accent(QStringLiteral("#2bd981"));

    auto *hostBar = window.findChild<QFrame *>(QStringLiteral("HostSearchBar"));
    auto *hostEdit = window.findChild<QLineEdit *>(QStringLiteral("HostSearchEdit"));
    auto *hostTree = window.findChild<QTreeWidget *>(QStringLiteral("HostTree"));
    QVERIFY(hostBar != nullptr && hostEdit != nullptr && hostTree != nullptr);
    hostTree->setFocus();
    QVERIFY2(colorDistance(leftBorderColor(hostBar), accent) > 100,
             "主机搜索栏未聚焦时不应显示强调色描边");
    hostEdit->setFocus();
    QVERIFY(hostEdit->hasFocus());
    QVERIFY2(colorDistance(leftBorderColor(hostBar), accent) < 60,
             "主机搜索框获得焦点后外框没有高亮");
    hostTree->setFocus();
    QVERIFY2(colorDistance(leftBorderColor(hostBar), accent) > 100,
             "焦点离开主机搜索框后外框高亮没有撤销");

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("SidebarStack"));
    QVERIFY(stack != nullptr);
    QFrame *productivityBar = nullptr;
    for (QToolButton *button : rail->findChildren<QToolButton *>()) {
        if (!button->isCheckable() || button->isChecked()) {
            continue;
        }
        QTest::mouseClick(button, Qt::LeftButton);
        for (QFrame *bar : stack->currentWidget()->findChildren<QFrame *>(
                 QStringLiteral("ProductivitySearchBar"))) {
            if (bar->isVisible()) {
                productivityBar = bar;
                break;
            }
        }
        if (productivityBar != nullptr) {
            break;
        }
    }
    QVERIFY2(productivityBar != nullptr, "没有找到可见的效率工具搜索栏");
    auto *productivityEdit = productivityBar->findChild<QLineEdit *>();
    QVERIFY(productivityEdit != nullptr);
    hostTree->setFocus();
    QVERIFY(colorDistance(leftBorderColor(productivityBar), accent) > 100);
    productivityEdit->setFocus();
    QVERIFY2(colorDistance(leftBorderColor(productivityBar), accent) < 60,
             "效率工具搜索框获得焦点后外框没有高亮");
}

void MainWindowShellTest::messageBoxDefaultButtonIsHighlighted()
{
    // 全局样式表把所有 QPushButton 画成同一种描边，若不单独给 :default 规则，确认框里
    // 回车会触发哪个按钮完全看不出来（拖拽上传的“是/否”就是这样）。
    // 与 main.cpp 一致使用 Fusion，焦点框是它画的；结束时还原，避免影响其他用例。
    const QString previousStyle = QApplication::style()->name();
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    const auto restoreStyle = qScopeGuard(
        [previousStyle] { QApplication::setStyle(QStyleFactory::create(previousStyle)); });
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    const QColor accent(QStringLiteral("#2bd981"));

    QMessageBox box(QMessageBox::Question, QStringLiteral("Upload"), QStringLiteral("Upload?"),
                    QMessageBox::Yes | QMessageBox::No, &window);
    box.setDefaultButton(QMessageBox::No);
    box.show();
    QVERIFY(QTest::qWaitForWindowExposed(&box));
    auto *yes = qobject_cast<QPushButton *>(box.button(QMessageBox::Yes));
    auto *no = qobject_cast<QPushButton *>(box.button(QMessageBox::No));
    QVERIFY(yes != nullptr && no != nullptr);
    QVERIFY(no->isDefault());

    QVERIFY2(colorDistance(leftBorderColor(no), accent) < 60, "默认按钮没有强调色描边");
    QVERIFY2(colorDistance(leftBorderColor(yes), accent) > 100, "非默认按钮也被高亮了");
    // 描边加粗时内边距同步收缩，两个按钮必须保持同样高度，避免焦点移动时按钮跳动。
    QCOMPARE(no->sizeHint().height(), yes->sizeHint().height());

    // 程序全局用 Fusion：它会在持焦点按钮的文字外画一个灰色填充的焦点框，叠在强调色描边
    // 里面很难看。全局样式表用 outline: 0 关掉它，持焦点与否按钮外观必须完全一致。
    box.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&box));
    // Fusion 只在键盘导航过（Tab / 方向键切换焦点）之后才画焦点框，这里直接置上该标记。
    box.setAttribute(Qt::WA_KeyboardFocusChange);
    no->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(no->hasFocus());
    const QImage focused = no->grab().toImage();
    yes->setFocus(Qt::TabFocusReason);
    QTRY_VERIFY(!no->hasFocus());
    box.setDefaultButton(QMessageBox::No);
    QVERIFY(no->isDefault());
    QVERIFY2(no->grab().toImage() == focused, "持焦点的按钮多画了一层焦点框");
}

void MainWindowShellTest::sidebarSelectionAndHoverStandOutFromBackground()
{
    // 侧栏选中卡片曾是 13% 品牌绿，浅色侧栏上与背景的色差只有 ~30，用户认不出当前项；
    // 悬停灰同样过浅。两种主题下都要求与侧栏底色拉开足够距离。
    for (const QString &theme : {QStringLiteral("light"), QStringLiteral("dark")}) {
        ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        QVERIFY2(database.setSetting(QStringLiteral("appearance/theme"), theme, &error),
                 qPrintable(error));
        HostRecord host;
        host.id = QStringLiteral("selection-contrast-host");
        host.kind = HostNodeKind::Host;
        host.name = QStringLiteral("h");
        host.host = QStringLiteral("127.0.0.1");
        host.port = quint16{1};
        host.username = QStringLiteral("test");
        QVERIFY2(database.saveHost(host, &error), qPrintable(error));
        CredentialVault vault(database);
        MainWindow window(&database, &vault);
        window.resize(1200, 800);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *tree = window.findChild<QTreeWidget *>(QStringLiteral("HostTree"));
        QVERIFY(tree != nullptr);
        QTreeWidgetItem *item = nullptr;
        for (QTreeWidgetItemIterator it(tree); *it != nullptr; ++it) {
            if ((*it)->text(0) == host.name || (*it)->data(0, Qt::UserRole).toString() == host.id) {
                item = *it;
                break;
            }
        }
        if (item == nullptr) {
            // 文本列可能为空（委托自绘），退回第一个可选中的行。
            for (QTreeWidgetItemIterator it(tree, QTreeWidgetItemIterator::Selectable);
                 *it != nullptr; ++it) {
                item = *it;
                break;
            }
        }
        QVERIFY2(item != nullptr, qPrintable(theme));
        tree->clearSelection();
        tree->viewport()->update();
        QCoreApplication::processEvents();
        const QRect rect = tree->visualItemRect(item);
        QVERIFY(rect.isValid());
        // 卡片顶部内侧、避开右上圆角：只会是卡片底色，不会碰到图标和文字。
        // 必须截整窗：单独截 viewport 底是透明的，半透明选中色不会与侧栏底色混合。
        const QPoint probe = tree->viewport()->mapTo(&window,
                                                     QPoint(rect.right() - 14, rect.top() + 4));
        const auto sample = [&window, probe] {
            const QImage image = window.grab().toImage();
            return image.pixelColor(probe * image.devicePixelRatio());
        };
        const QColor background = sample();
        item->setSelected(true);
        tree->viewport()->repaint();
        const QColor selected = sample();
        QVERIFY2(colorDistance(selected, background) > 40,
                 qPrintable(theme + QStringLiteral(" selected ") + selected.name()
                            + QStringLiteral(" vs ") + background.name()));

        const QColor hover(tree->property("hostHoverBackgroundColor").toString());
        QVERIFY2(colorDistance(hover, background) > 40,
                 qPrintable(theme + QStringLiteral(" hover ") + hover.name()
                            + QStringLiteral(" vs ") + background.name()));
    }
}

void MainWindowShellTest::navigationRailSelectionAndHoverStandOut()
{
    // 左侧导航栏底色本身带灰，选中图标的底色曾只比它深一点，认不出当前页；通用悬停色甚至比
    // 导航栏底色更浅。两种主题下都要求选中色、悬停色与导航栏底色明显拉开。
    for (const QString &theme : {QStringLiteral("light"), QStringLiteral("dark")}) {
        ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
        QString error;
        QVERIFY2(database.initialize(&error), qPrintable(error));
        QVERIFY2(database.setSetting(QStringLiteral("appearance/theme"), theme, &error),
                 qPrintable(error));
        CredentialVault vault(database);
        MainWindow window(&database, &vault);
        window.resize(1200, 800);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
        QVERIFY(rail != nullptr);
        QToolButton *checked = nullptr;
        QToolButton *unchecked = nullptr;
        for (QToolButton *button : rail->findChildren<QToolButton *>()) {
            if (!button->isCheckable() || !button->isVisible()) {
                continue;
            }
            if (button->isChecked() && checked == nullptr) {
                checked = button;
            } else if (!button->isChecked() && unchecked == nullptr) {
                unchecked = button;
            }
        }
        QVERIFY(checked != nullptr && unchecked != nullptr);

        const auto sample = [&window](QWidget *widget, const QPoint &local) {
            const QImage image = window.grab().toImage();
            return image.pixelColor(widget->mapTo(&window, local) * image.devicePixelRatio());
        };
        // 导航栏底色取栏内最下方空白处；按钮底色取按钮上沿居中处，避开圆角与图标。
        const QColor railBackground = sample(rail, QPoint(rail->width() / 2, rail->height() - 4));
        const QPoint buttonProbe(checked->width() / 2, 3);
        const QColor selected = sample(checked, buttonProbe);
        QVERIFY2(colorDistance(selected, railBackground) > 100,
                 qPrintable(theme + QStringLiteral(" selected ") + selected.name()
                            + QStringLiteral(" vs ") + railBackground.name()));

        QTest::mouseMove(unchecked, unchecked->rect().center());
        QTRY_VERIFY(unchecked->underMouse());
        unchecked->repaint();
        const QColor hovered = sample(unchecked, buttonProbe);
        QVERIFY2(colorDistance(hovered, railBackground) > 30,
                 qPrintable(theme + QStringLiteral(" hover ") + hovered.name()
                            + QStringLiteral(" vs ") + railBackground.name()));
    }
}

void MainWindowShellTest::forwardingPageFollowsActiveTerminalHost()
{
    QString error;
    QList<HostRecord> hosts;
    for (const QString &id : {QStringLiteral("follow-host-a"), QStringLiteral("follow-host-b")}) {
        HostRecord host;
        host.id = id;
        host.kind = HostNodeKind::Host;
        host.name = id;
        // 不可达端口：只需要连接计划写入面板，测试不等待任何网络结果。
        host.host = QStringLiteral("127.0.0.1");
        host.port = quint16{1};
        host.username = QStringLiteral("test");
        QVERIFY2(m_database->saveHost(host, &error), qPrintable(error));
        hosts.append(host);
    }

    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("SidebarStack"));
    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(tabs != nullptr && newTabButton != nullptr && stack != nullptr && rail != nullptr);
    auto *forwardingPage = stack->widget(2);
    auto *hostCombo = forwardingPage->findChild<QComboBox *>(QStringLiteral("PortForwardHostCombo"));
    QVERIFY(hostCombo != nullptr);

    for (const HostRecord &host : hosts) {
        QTest::mouseClick(newTabButton, Qt::LeftButton);
        auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(tabs->count() - 1));
        QVERIFY(workspace != nullptr);
        ConnectionTarget target;
        target.id = host.id;
        target.host = host.host;
        target.port = *host.port;
        target.username = host.username;
        workspace->activePane()->connectToHosts({target});
    }
    QCOMPARE(tabs->count(), 2);
    tabs->setCurrentIndex(1);

    // 先把选择器停在另一台主机上，才能区分“跟随了终端”与“碰巧是默认第一项”。
    hostCombo->setCurrentIndex(hostCombo->findData(hosts.at(0).id));
    QToolButton *forwardingButton = nullptr;
    for (QToolButton *button : rail->findChildren<QToolButton *>()) {
        if (button->accessibleName() == QStringLiteral("Port forwarding")) {
            forwardingButton = button;
        }
    }
    QVERIFY(forwardingButton != nullptr);
    QTest::mouseClick(forwardingButton, Qt::LeftButton);
    QCOMPARE(stack->currentWidget(), forwardingPage);
    QCOMPARE(hostCombo->currentData().toString(), hosts.at(1).id);

    tabs->setCurrentIndex(0);
    QCOMPARE(hostCombo->currentData().toString(), hosts.at(0).id);
}

void MainWindowShellTest::hostSearchShortcutSwitchesToHostsPageFromAnywhere()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    auto *stack = window.findChild<QStackedWidget *>(QStringLiteral("SidebarStack"));
    auto *panel = window.findChild<QWidget *>(QStringLiteral("SidebarPanel"));
    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(tabs != nullptr && newTabButton != nullptr && stack != nullptr && panel != nullptr
            && rail != nullptr);
    auto *hostManager = window.findChild<HostManagerWidget *>();
    QVERIFY(hostManager != nullptr);
    auto *searchEdit = hostManager->findChild<QLineEdit *>(QStringLiteral("HostSearchEdit"));
    QVERIFY(searchEdit != nullptr);

    const QKeySequence hostSearchShortcut =
        TerminalSettings::defaultShortcuts().value(QStringLiteral("hosts.search"));
#if defined(Q_OS_MACOS)
    QCOMPARE(hostSearchShortcut, QKeySequence(QStringLiteral("Ctrl+Shift+F")));
#else
    QCOMPARE(hostSearchShortcut, QKeySequence(QStringLiteral("Ctrl+Shift+H")));
#endif
    QVERIFY2(TerminalSettings::defaultShortcuts().value(QStringLiteral("files.toggle"))
                 != hostSearchShortcut,
             "远程文件管理不能再占用搜索主机的快捷键");

    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    TerminalPane *pane = workspace->activePane();
    QTRY_VERIFY_WITH_TIMEOUT(pane->isConnected(), 8000);
    auto *view = pane->findChild<TerminalView *>();
    QVERIFY(view != nullptr);

    // 先切到其他侧栏页，再点一次当前导航按钮把侧栏收起。
    QList<QToolButton *> navButtons;
    for (QToolButton *button : rail->findChildren<QToolButton *>()) {
        if (button->isCheckable()) {
            navButtons.append(button);
        }
    }
    QVERIFY(navButtons.size() >= 2);
    QToolButton *otherButton = nullptr;
    for (QToolButton *button : navButtons) {
        if (!button->isChecked()) {
            otherButton = button;
            break;
        }
    }
    QVERIFY(otherButton != nullptr);
    QTest::mouseClick(otherButton, Qt::LeftButton);
    QVERIFY(stack->currentWidget() != hostManager);
    QTest::mouseClick(otherButton, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(!panel->isVisible(), 3000);

    view->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QVERIFY(view->hasFocus());
    searchEdit->setText(QStringLiteral("old"));

    QTest::keySequence(view, hostSearchShortcut);
    QVERIFY2(panel->isVisible(), "搜索主机快捷键没有展开已收起的侧栏");
    QCOMPARE(stack->currentWidget(), static_cast<QWidget *>(hostManager));
    QVERIFY2(searchEdit->hasFocus(), "搜索主机快捷键没有把焦点交给主机搜索框");
    QCOMPARE(searchEdit->selectedText(), QStringLiteral("old"));
    searchEdit->clear();
}

void MainWindowShellTest::commandPaletteUsesQuickPopupAndTriggersAction()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    TerminalPane *pane = workspace->activePane();
    QTRY_VERIFY_WITH_TIMEOUT(pane->isConnected(), 8000);
    auto *view = pane->findChild<TerminalView *>();
    QVERIFY(view != nullptr);
    view->setFocus();
    QVERIFY(QTest::qWaitForWindowActive(&window));

    QTest::keySequence(view, TerminalSettings::defaultShortcuts().value(
                                 QStringLiteral("command.palette")));
    auto *popup = window.findChild<QuickCommandPopup *>(QStringLiteral("QuickCommandPopup"));
    QVERIFY2(popup != nullptr && popup->isVisible(), "命令面板应以快速浮层弹出");
    QCOMPARE(popup->mode(), QuickCommandPopup::Mode::Actions);
    QVERIFY2(QApplication::activeModalWidget() == nullptr, "命令面板不应再是模态对话框");
    QVERIFY(popup->visibleCount() > 3);

    auto *search = popup->findChild<QLineEdit *>(QStringLiteral("QuickCommandSearch"));
    QVERIFY(search != nullptr);
    const QString searchText =
        QCoreApplication::translate("MainWindow", "Search Terminal Output");
    search->setText(searchText);
    QCOMPARE(popup->visibleCount(), 1);
    QCOMPARE(popup->visibleTitleAt(0), searchText);
    QTest::keyClick(search, Qt::Key_Return);
    QVERIFY(!popup->isVisible());
    QTRY_VERIFY_WITH_TIMEOUT(pane->isSearchBarVisible(), 2000);
}

void MainWindowShellTest::productivityHeaderActionsShareSidebarTitleRow()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    QToolButton *hostsButton = nullptr;
    QToolButton *productivityButton = nullptr;
    for (QToolButton *button : rail->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (button->accessibleName() == QStringLiteral("Hosts")) {
            hostsButton = button;
        } else if (button->accessibleName() == QStringLiteral("Productivity")) {
            productivityButton = button;
        }
    }
    QVERIFY(hostsButton != nullptr && productivityButton != nullptr);

    auto *title = window.findChild<QLabel *>(QStringLiteral("SidebarHeader"));
    auto *addHost = window.findChild<QAbstractButton *>(QStringLiteral("HostAddButton"));
    auto *newSnippet = window.findChild<QAbstractButton *>(QStringLiteral("productivityNewSnippet"));
    QVERIFY(title != nullptr && addHost != nullptr && newSnippet != nullptr);
    // 两组动作都必须挂在标题所在的同一行，而不是留在各自页面内部。
    QCOMPARE(newSnippet->parentWidget()->parentWidget(), title->parentWidget());

    QTest::mouseClick(hostsButton, Qt::LeftButton);
    QVERIFY(addHost->isVisible());
    QVERIFY(!newSnippet->isVisible());

    QTest::mouseClick(productivityButton, Qt::LeftButton);
    QVERIFY(newSnippet->isVisible());
    QVERIFY(!addHost->isVisible());
    QVERIFY2(!window.findChild<QWidget *>(QStringLiteral("productivityBroadcastPage")),
             "效率工具不应再有广播输入页");

    QTest::mouseClick(hostsButton, Qt::LeftButton);
    QVERIFY(addHost->isVisible());
    QVERIFY(!newSnippet->isVisible());
}

void MainWindowShellTest::snippetCommandPreviewHasNoBox()
{
    SnippetRecord snippet;
    snippet.id = QStringLiteral("preview-no-box-snippet");
    snippet.kind = SnippetNodeKind::Snippet;
    snippet.name = QStringLiteral("内存占用");
    snippet.command = QStringLiteral("free -m");
    snippet.sortOrder = -2000;
    QString error;
    QVERIFY2(m_database->saveSnippet(snippet, &error), qPrintable(error));

    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *service = window.findChild<TerminalSettingsService *>();
    QVERIFY(service != nullptr);
    TerminalSettings settings = service->currentSettings();
    settings.themeMode = ThemeMode::Light;
    QVERIFY2(service->save(settings, &error), qPrintable(error));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    QToolButton *productivityButton = navigationButtonNamed(rail, QStringLiteral("Productivity"));
    QVERIFY(productivityButton != nullptr);
    QTest::mouseClick(productivityButton, Qt::LeftButton);
    // 悬停会让行变色并亮出按钮，干扰取样。
    QCursor::setPos(window.mapToGlobal(QPoint(window.width() - 10, window.height() - 10)));

    QLabel *preview = nullptr;
    QLabel *title = nullptr;
    QTRY_VERIFY([&] {
        for (QLabel *label : window.findChildren<QLabel *>(QStringLiteral("ProductivityCommandPreview"))) {
            if (label->isVisible() && label->text() == snippet.command) {
                preview = label;
                title = label->parentWidget()->findChild<QLabel *>(QStringLiteral("ProductivityRowTitle"));
                return true;
            }
        }
        return false;
    }());
    QVERIFY(title != nullptr);
    QTest::qWait(50);

    // 文字左缘与标题对齐（同一列），不再被内边距推进去。
    QCOMPARE(preview->mapTo(&window, QPoint(0, 0)).x(), title->mapTo(&window, QPoint(0, 0)).x());
    QCOMPARE(preview->contentsRect(), preview->rect());

    const QImage image = window.grab().toImage();
    const qreal ratio = image.devicePixelRatio();
    const auto pixelAt = [&](const QPoint &local) {
        const QPoint point = preview->mapTo(&window, local);
        return image.pixelColor(qRound(point.x() * ratio), qRound(point.y() * ratio));
    };
    // 命令很短，标签右端是空白；它必须与标签上方行间距处的行底色一致。
    const QColor inside = pixelAt(QPoint(preview->width() - 4, preview->height() / 2));
    const QColor rowBackground = pixelAt(QPoint(preview->width() - 4, -2));
    const int diff = qAbs(inside.red() - rowBackground.red())
                     + qAbs(inside.green() - rowBackground.green())
                     + qAbs(inside.blue() - rowBackground.blue());
    QVERIFY2(diff <= 6, qPrintable(QStringLiteral("命令预览仍有底色块：") + inside.name()
                                   + QStringLiteral(" vs ") + rowBackground.name()));
}

void MainWindowShellTest::productivityViewSwitcherHasNoBorder()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *service = window.findChild<TerminalSettingsService *>();
    QVERIFY(service != nullptr);
    TerminalSettings settings = service->currentSettings();
    settings.themeMode = ThemeMode::Light;
    QString error;
    QVERIFY2(service->save(settings, &error), qPrintable(error));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    QToolButton *productivityButton = navigationButtonNamed(rail, QStringLiteral("Productivity"));
    QVERIFY(productivityButton != nullptr);
    QTest::mouseClick(productivityButton, Qt::LeftButton);
    QCursor::setPos(window.mapToGlobal(QPoint(window.width() - 10, window.height() - 10)));

    auto *switcher = window.findChild<QFrame *>(QStringLiteral("ProductivityViewSwitcher"));
    QVERIFY(switcher != nullptr);
    QTRY_VERIFY(switcher->isVisible());
    QTest::qWait(50);

    const QImage image = window.grab().toImage();
    const qreal ratio = image.devicePixelRatio();
    const auto pixelAt = [&](const QPoint &local) {
        const QPoint point = switcher->mapTo(&window, local);
        return image.pixelColor(qRound(point.x() * ratio), qRound(point.y() * ratio));
    };
    // 左缘竖直居中处避开圆角；内侧 2px 落在按钮外的底座边距里。
    const int midY = switcher->height() / 2;
    const QColor edge = pixelAt(QPoint(0, midY));
    const QColor inner = pixelAt(QPoint(2, midY));
    const int diff = qAbs(edge.red() - inner.red()) + qAbs(edge.green() - inner.green())
                     + qAbs(edge.blue() - inner.blue());
    QVERIFY2(diff <= 6, qPrintable(QStringLiteral("切换器仍有描边：") + edge.name()
                                   + QStringLiteral(" vs ") + inner.name()));
}

void MainWindowShellTest::productivityViewSwitcherSelectionIsVisibleInLightTheme()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *service = window.findChild<TerminalSettingsService *>();
    QVERIFY(service != nullptr);
    TerminalSettings settings = service->currentSettings();
    settings.themeMode = ThemeMode::Light;
    QString error;
    QVERIFY2(service->save(settings, &error), qPrintable(error));

    auto *rail = window.findChild<QWidget *>(QStringLiteral("NavigationRail"));
    QVERIFY(rail != nullptr);
    for (QToolButton *button : rail->findChildren<QToolButton *>(QString(), Qt::FindDirectChildrenOnly)) {
        if (button->accessibleName() == QStringLiteral("Productivity")) {
            QTest::mouseClick(button, Qt::LeftButton);
        }
    }
    auto *snippetsView = window.findChild<QToolButton *>(QStringLiteral("productivitySnippetsView"));
    auto *historyView = window.findChild<QToolButton *>(QStringLiteral("productivityHistoryView"));
    QVERIFY(snippetsView != nullptr && historyView != nullptr);
    QVERIFY(snippetsView->isVisible() && historyView->isVisible());

    // 切换器紧跟标题、位于"新建片段"左侧，同在标题行内。
    auto *title = window.findChild<QLabel *>(QStringLiteral("SidebarHeader"));
    auto *newSnippet = window.findChild<QAbstractButton *>(QStringLiteral("productivityNewSnippet"));
    QVERIFY(title != nullptr && newSnippet != nullptr);
    const QRect titleRect(title->mapTo(&window, QPoint(0, 0)), title->size());
    const QPoint switcherPos = snippetsView->mapTo(&window, QPoint(0, 0));
    const QPoint newSnippetPos = newSnippet->mapTo(&window, QPoint(0, 0));
    QVERIFY2(switcherPos.x() > titleRect.right() && switcherPos.x() < titleRect.right() + 40,
             "视图切换器必须紧跟在标题右侧");
    QVERIFY(switcherPos.x() < newSnippetPos.x());
    QVERIFY(qAbs((switcherPos.y() + snippetsView->height() / 2) - titleRect.center().y()) <= 6);

    // 鼠标停在按钮上会触发悬停底色，干扰对未选中态的取样。
    QCursor::setPos(window.mapToGlobal(QPoint(window.width() - 10, window.height() - 10)));
    QTest::qWait(50);

    const auto fillAt = [&window](QToolButton *button) {
        // 必须从整窗渲染结果里取样，才是叠在侧栏底色上用户实际看到的颜色；取左上内侧，
        // 避开居中的图标和圆角。
        const QImage image = window.grab().toImage();
        const qreal ratio = image.devicePixelRatio();
        const QPoint point = button->mapTo(&window, QPoint(6, button->height() / 2));
        return image.pixelColor(qRound(point.x() * ratio), qRound(point.y() * ratio));
    };
    const auto distance = [](const QColor &a, const QColor &b) {
        return qAbs(a.red() - b.red()) + qAbs(a.green() - b.green()) + qAbs(a.blue() - b.blue());
    };

    for (QToolButton *selected : {historyView, snippetsView}) {
        QTest::mouseClick(selected, Qt::LeftButton);
        QCursor::setPos(window.mapToGlobal(QPoint(window.width() - 10, window.height() - 10)));
        QTest::qWait(20);
        QToolButton *other = selected == snippetsView ? historyView : snippetsView;
        QVERIFY(selected->isChecked() && !other->isChecked());
        const QColor selectedFill = fillAt(selected);
        const QColor otherFill = fillAt(other);
        QVERIFY2(distance(selectedFill, otherFill) >= 60,
                 qPrintable(QStringLiteral("选中按钮 %1 与未选中按钮 %2 底色过于接近")
                                .arg(selectedFill.name(), otherFill.name())));
    }
}

void MainWindowShellTest::sidebarWidthIsRestoredOnNextLaunch()
{
    int draggedWidth = 0;
    {
        MainWindow window(m_database, m_vault);
        window.resize(1400, 800);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        auto *splitter = window.findChild<QSplitter *>(QStringLiteral("SidebarSplitter"));
        QVERIFY(splitter != nullptr);
        QSplitterHandle *handle = splitter->handle(1);
        QVERIFY(handle != nullptr);

        // 通过真实拖动把手改变宽度，而不是直接 setSizes：只有拖动才会发出 splitterMoved，
        // 用例必须覆盖"用户拖动 → 落库"这条完整路径，否则漏掉信号连接照样能通过。
        const QPoint grabPoint = handle->rect().center();
        QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, grabPoint);
        QTest::mouseMove(handle, grabPoint + QPoint(90, 0));
        QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, grabPoint + QPoint(90, 0));

        draggedWidth = splitter->sizes().constFirst();
        QVERIFY2(draggedWidth > 320,
                 qPrintable(QStringLiteral("拖动后侧栏宽度仍是 %1，用例没有真正改变宽度")
                                .arg(draggedWidth)));

        // 析构会补写尚未超时的防抖定时器，这里同时覆盖"拖完立刻关窗"的路径。
    }

    QString error;
    const std::optional<int> stored =
        m_database->intSetting(QStringLiteral("layout/sidebar_width"), &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(*stored, draggedWidth);

    MainWindow restarted(m_database, m_vault);
    restarted.resize(1400, 800);
    restarted.show();
    QVERIFY(QTest::qWaitForWindowExposed(&restarted));
    auto *restoredSplitter = restarted.findChild<QSplitter *>(QStringLiteral("SidebarSplitter"));
    QVERIFY(restoredSplitter != nullptr);
    QCOMPARE(restoredSplitter->sizes().constFirst(), draggedWidth);
}

void MainWindowShellTest::terminalContextMenuUploadsToTerminalDirectoryNotFileManager()
{
    TerminalWorkspace workspace;
    workspace.resize(800, 500);
    workspace.show();
    QVERIFY(QTest::qWaitForWindowExposed(&workspace));

    ConnectionTarget target;
    target.id = QStringLiteral("layer-1");
    target.displayName = QStringLiteral("test-host");
    target.host = QStringLiteral("127.0.0.1");
    target.port = 1;
    target.username = QStringLiteral("tester");

    TerminalPane *pane = workspace.activePane();
    QVERIFY(pane != nullptr);
    pane->m_shellReady = true;
    pane->m_ownedTargets = {target};
    pane->m_lastKnownCwd.insert(target.stableKey(), QStringLiteral("/srv/app"));

    // 文件管理器故意停在另一条路径，并且不调用 setAvailableTargets：那会立刻去连服务器。
    // 这里只摆出“选中了另一台机、地址框是别的目录”的对照状态。
    auto *fileManager = workspace.findChild<RemoteFileManagerWidget *>();
    QVERIFY(fileManager != nullptr);
    fileManager->m_targets = {target};
    fileManager->m_targetCombo->blockSignals(true);
    fileManager->m_targetCombo->addItem(QStringLiteral("layer"));
    fileManager->m_targetCombo->setCurrentIndex(0);
    fileManager->m_targetCombo->blockSignals(false);
    fileManager->m_pathEdit->setText(QStringLiteral("/home/other"));

    QTemporaryDir tempDir;
    QVERIFY(tempDir.isValid());
    const QString payloadPath = tempDir.filePath(QStringLiteral("payload.txt"));
    QFile payload(payloadPath);
    QVERIFY(payload.open(QIODevice::WriteOnly));
    QCOMPARE(payload.write(QByteArrayLiteral("x")), qint64(1));
    payload.close();

    auto *terminalView = workspace.findChild<TerminalView *>();
    QVERIFY(terminalView != nullptr);
    QMenu *menu = terminalView->createTerminalContextMenu();
    QAction *uploadAction = nullptr;
    for (QAction *action : menu->actions()) {
        if (action->text().contains(QStringLiteral("Upload to the current remote directory"))) {
            uploadAction = action;
            break;
        }
    }
    QVERIFY2(uploadAction != nullptr, "终端右键菜单没有提供当前远程目录上传动作");

    // 文件选择器在槽函数里模态执行，嵌套事件循环会让这个定时器跑起来。选中刚创建的
    // 本地文件并接受；若实现误弹出“未连接”之类的提示框，则关掉它，让断言看到队列为空。
    QTimer pump;
    pump.setInterval(0);
    QObject::connect(&pump, &QTimer::timeout, &workspace, [&]() {
        if (auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget())) {
            dialog->selectFile(payloadPath);
            // accept() 在 QFileDialog 上是 protected；经 QDialog 的公开入口做虚调用，
            // 仍然会走进子类的校验并按“已选择”关闭对话框。
            static_cast<QDialog *>(dialog)->accept();
            return;
        }
        if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            box->reject();
        }
    });
    pump.start();
    uploadAction->trigger();
    pump.stop();
    delete menu;

    auto *queueList = fileManager->findChild<QListWidget *>(QStringLiteral("SftpTransferQueue"));
    QVERIFY(queueList != nullptr);
    QCOMPARE(queueList->count(), 1);
    auto *nameLabel = queueList->findChild<QLabel *>(QStringLiteral("SftpQueueItemName"));
    QVERIFY(nameLabel != nullptr);
    QCOMPARE(nameLabel->text(), QStringLiteral("Upload payload.txt → /srv/app"));
}

void MainWindowShellTest::remoteFilesSlideContinuously()
{
    TerminalWorkspace workspace;
    workspace.resize(1200, 700);
    workspace.show();
    QVERIFY(QTest::qWaitForWindowExposed(&workspace));
    workspace.setFileManagerVisible(true);
    auto *viewport = workspace.findChild<QWidget *>(QStringLiteral("RemoteFileViewport"));
    auto *animation = workspace.findChild<QVariantAnimation *>(QStringLiteral("RemoteFileSlideAnimation"));
    QVERIFY(viewport && animation);
    // 主动定位动画时刻，避免依赖机器帧率；开头只应露出窄条而不是直接跳到最小宽度。
    animation->setCurrentTime(55);
    QVERIFY(viewport->width() > 0 && viewport->width() < 100);
    animation->setCurrentTime(220);
    const int expanded = viewport->width();
    workspace.setFileManagerVisible(false);
    const auto animations = workspace.findChildren<QVariantAnimation *>(QStringLiteral("RemoteFileSlideAnimation"));
    animation = animations.last();
    animation->setCurrentTime(165);
    QVERIFY(viewport->width() > 0 && viewport->width() < 100);
    const int intermediate = viewport->width();
    workspace.setFileManagerVisible(true);
    QCOMPARE(viewport->width(), intermediate);
    QTRY_COMPARE(viewport->width(), expanded);
    workspace.setFileManagerVisible(false);
    QTRY_VERIFY(viewport->isHidden());
    QVERIFY(!workspace.isFileManagerVisible());
}

void MainWindowShellTest::sidebarToggleAnimatesAndRestoresWidth()
{
    MainWindow window(m_database, m_vault);
    window.resize(1400, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *panel = window.findChild<QWidget *>(QStringLiteral("SidebarPanel"));
    auto *splitter = window.findChild<QSplitter *>(QStringLiteral("SidebarSplitter"));
    QVERIFY(panel != nullptr && splitter != nullptr);
    QToolButton *sidebarButton = nullptr;
    for (QToolButton *button : window.findChildren<QToolButton *>()) {
        if (button->property("chromeRole").toString() == QStringLiteral("sidebar")) {
            sidebarButton = button;
            break;
        }
    }
    QVERIFY(sidebarButton != nullptr);

    const int expandedWidth = panel->width();
    QTest::mouseClick(sidebarButton, Qt::LeftButton);
    // 动画不是阻塞式 setVisible：事件循环返回时侧栏仍应有一段过渡宽度，而不是瞬间跳到目标。
    QVERIFY(panel->isVisible());
    QVERIFY(panel->width() > 0);
    // 固定动画时刻检查末段：剩余约 6% 时仍必须逐像素收起，不能卡在内容最小宽度。
    auto *animation = window.findChild<QVariantAnimation *>();
    QVERIFY(animation != nullptr);
    animation->setCurrentTime(animation->duration() * 3 / 4);
    QVERIFY2(splitter->sizes().first() < expandedWidth / 4,
             "收起末段必须小于原宽度的四分之一，不能到一半后突然隐藏");
    auto *content = panel->findChild<QWidget *>(QStringLiteral("SidebarSlidingContent"));
    QVERIFY(content != nullptr);
    QCOMPARE(content->width(), expandedWidth);
    QCOMPARE(content->x(), panel->width() - expandedWidth);
    QTRY_VERIFY_WITH_TIMEOUT(!panel->isVisible(), 1000);

    QTest::mouseClick(sidebarButton, Qt::LeftButton);
    // 展开的前四分之一也必须从边缘连续滑入，内容宽度和方向与收起完全对称。
    animation = window.findChild<QVariantAnimation *>();
    QVERIFY(animation != nullptr);
    animation->setCurrentTime(animation->duration() / 4);
    QVERIFY(splitter->sizes().first() > 0);
    QVERIFY(splitter->sizes().first() < expandedWidth / 4);
    QCOMPARE(content->width(), expandedWidth);
    QCOMPARE(content->x(), panel->width() - expandedWidth);
    // 中途反向不应跳回起点，也不能把过渡宽度当成用户的展开宽度。
    const int intermediateWidth = panel->width();
    QTest::mouseClick(sidebarButton, Qt::LeftButton);
    QCOMPARE(panel->width(), intermediateWidth);
    QTRY_VERIFY_WITH_TIMEOUT(!panel->isVisible(), 1000);
    QTest::mouseClick(sidebarButton, Qt::LeftButton);
    QTRY_VERIFY_WITH_TIMEOUT(panel->isVisible(), 1000);
    QTRY_VERIFY_WITH_TIMEOUT(panel->width() >= expandedWidth - 2, 1000);
}

void MainWindowShellTest::sidebarDividerDoubleClickHidesWithoutPromptWhenDisabled()
{
    MainWindow window(m_database, m_vault);
    window.resize(1400, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *service = window.findChild<TerminalSettingsService *>();
    auto *splitter = window.findChild<QSplitter *>(QStringLiteral("SidebarSplitter"));
    auto *panel = window.findChild<QWidget *>(QStringLiteral("SidebarPanel"));
    QVERIFY(service != nullptr && splitter != nullptr && panel != nullptr);
    TerminalSettings settings = service->currentSettings();
    settings.sidebarDoubleClickPrompt = false;
    QString error;
    QVERIFY2(service->save(settings, &error), qPrintable(error));

    QSplitterHandle *handle = splitter->handle(1);
    QVERIFY(handle != nullptr);
    QTest::mouseDClick(handle, Qt::LeftButton, Qt::NoModifier, handle->rect().center());
    QTRY_VERIFY_WITH_TIMEOUT(!panel->isVisible(), 1000);
    QVERIFY(!service->currentSettings().sidebarDoubleClickPrompt);
}

void MainWindowShellTest::duplicateMenuItemOpensASecondCopyOfTheTab()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *tabBar = window.findChild<QTabBar *>(QStringLiteral("SessionTitleTabs"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    QVERIFY(tabs != nullptr && tabBar != nullptr && newTabButton != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    launchFirstLocalTerminal(window);
    auto *source = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(source != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(source->activePane()->isConnected(), 8000);
    const QString sourceTitle = tabs->tabText(0);

    // 空白处右键只应给出"新建"，不能提供无从下手的"复制会话"。
    std::unique_ptr<QMenu> blankMenu(window.createSessionTabMenu(-1, &window));
    for (const QAction *action : blankMenu->actions()) {
        QVERIFY2(action->text() != QStringLiteral("Duplicate session"),
                 "标题栏空白处的菜单不应包含复制会话");
    }

    std::unique_ptr<QMenu> menu(window.createSessionTabMenu(0, &window));
    QAction *duplicateAction = nullptr;
    for (QAction *action : menu->actions()) {
        if (action->text() == QStringLiteral("Duplicate session")) {
            duplicateAction = action;
        }
    }
    QVERIFY2(duplicateAction != nullptr, "标签右键菜单缺少复制会话");
    duplicateAction->trigger();

    QCOMPARE(tabs->count(), 2);
    QCOMPARE(tabBar->count(), 2);
    QCOMPARE(tabs->tabText(1), sourceTitle);
    auto *copy = qobject_cast<TerminalWorkspace *>(tabs->widget(1));
    QVERIFY(copy != nullptr);
    QCOMPARE(tabs->currentWidget(), copy);
    QVERIFY(copy->activePane() != source->activePane());
    // 副本必须真的起了一个可交互的会话，而不是留下空面板等用户再点一次。
    QTRY_VERIFY_WITH_TIMEOUT(copy->activePane()->isConnected(), 8000);
    QVERIFY(source->activePane()->isConnected());
}

void MainWindowShellTest::detectedDistributionIsPersistedAndShownInSidebar()
{
    HostRecord host;
    host.id = QStringLiteral("main-window-distribution-host");
    host.kind = HostNodeKind::Host;
    host.name = QStringLiteral("待识别系统的主机");
    host.host = QStringLiteral("192.0.2.31");
    host.username = QStringLiteral("root");
    host.port = 22;
    QString error;
    QVERIFY2(m_database->saveHost(host, &error), qPrintable(error));

    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *tabs = window.findChild<QTabWidget *>(QStringLiteral("TerminalPages"));
    auto *newTabButton = window.findChild<QToolButton *>(QStringLiteral("TitleNewTabButton"));
    auto *hostManager = window.findChild<HostManagerWidget *>();
    QVERIFY(tabs != nullptr && newTabButton != nullptr && hostManager != nullptr);
    QTest::mouseClick(newTabButton, Qt::LeftButton);
    auto *workspace = qobject_cast<TerminalWorkspace *>(tabs->widget(0));
    QVERIFY(workspace != nullptr);
    TerminalPane *pane = workspace->activePane();
    QVERIFY(pane != nullptr);

    auto *tree = hostManager->findChild<QTreeWidget *>();
    QVERIFY(tree != nullptr);
    const QSize comparisonSize(20, 20);
    QList<QTreeWidgetItem *> matches =
        tree->findItems(host.name, Qt::MatchExactly | Qt::MatchRecursive);
    QVERIFY2(!matches.isEmpty(), "主机未出现在侧栏");
    const QImage beforePixels = matches.constFirst()->icon(0).pixmap(comparisonSize).toImage();

    // 直接触发终端层的上报信号，把主窗口的持久化与刷新这一段单独验证出来：真实探测依赖
    // 远端服务器，而“收到结果后是否写库并换图标”属于本地逻辑，必须能脱离网络回归。
    ConnectionTarget target;
    target.id = host.id;
    target.host = host.host;
    target.username = host.username;
    target.port = host.port.value_or(quint16{22});
    QVERIFY(QMetaObject::invokeMethod(pane,
                                      "remoteDistributionDetected",
                                      Qt::DirectConnection,
                                      Q_ARG(ConnectionTarget, target),
                                      Q_ARG(QString, QStringLiteral("ubuntu")),
                                      Q_ARG(QString, QStringLiteral("24.04"))));

    const std::optional<HostRecord> stored = m_database->findHost(host.id, &error);
    QVERIFY2(stored.has_value(), qPrintable(error));
    QCOMPARE(stored->distributionId, QStringLiteral("ubuntu"));
    QCOMPARE(stored->distributionVersionId, QStringLiteral("24.04"));

    matches = tree->findItems(host.name, Qt::MatchExactly | Qt::MatchRecursive);
    QVERIFY2(!matches.isEmpty(), "刷新后主机从侧栏消失");
    const QImage afterPixels = matches.constFirst()->icon(0).pixmap(comparisonSize).toImage();
    QCOMPARE(afterPixels,
             HostDistributionIcon::iconFor(QStringLiteral("ubuntu"))
                 .pixmap(comparisonSize)
                 .toImage());
    QVERIFY2(afterPixels != beforePixels, "识别结果没有让侧栏图标发生变化");
    QVERIFY2(matches.constFirst()->toolTip(0).contains(QStringLiteral("Ubuntu 24.04")),
             qPrintable(matches.constFirst()->toolTip(0)));
}

void MainWindowShellTest::languageChangeRetranslatesMenuBar()
{
    LocalizationService localization;
    MainWindow window(m_database, m_vault, &localization);

    QMenuBar *menuBar = window.menuBar();
    QVERIFY(menuBar != nullptr);

    const auto findMenu = [menuBar](const QStringList &acceptedTitles) -> QMenu * {
        const QList<QAction *> actions = menuBar->actions();
        for (QAction *action : actions) {
            if (action->menu() != nullptr && acceptedTitles.contains(action->menu()->title())) {
                return action->menu();
            }
        }
        return nullptr;
    };

    // 源语言是英文；zh_CN 通过 :/i18n/shellium_zh_CN.qm 提供翻译。
    QMenu *connectionMenu = findMenu({QStringLiteral("Connection"), QString::fromUtf8("连接")});
    QVERIFY(connectionMenu != nullptr);
    QCOMPARE(connectionMenu->title(), QStringLiteral("Connection"));
    QVERIFY(!connectionMenu->actions().isEmpty());
    QCOMPARE(connectionMenu->actions().constFirst()->text(), QStringLiteral("Connect to Server"));

    QVERIFY(localization.apply(QStringLiteral("zh_CN")));
    // 安装翻译器后 Qt 会向各顶层控件投递 LanguageChange；测试无事件循环，手动冲刷。
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);

    QCOMPARE(connectionMenu->title(), QString::fromUtf8("连接"));
    QCOMPARE(connectionMenu->actions().constFirst()->text(), QString::fromUtf8("连接服务器"));

    QVERIFY(localization.apply(QStringLiteral("en")));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    QCOMPARE(connectionMenu->title(), QStringLiteral("Connection"));
    QCOMPARE(connectionMenu->actions().constFirst()->text(), QStringLiteral("Connect to Server"));

    // 常驻侧栏控件也必须随 i18n::onRetranslate 立即热切换，而不是等重开窗口。
    auto *addHostButton = window.findChild<QAbstractButton *>(QStringLiteral("HostAddButton"));
    QVERIFY(addHostButton != nullptr);
    QCOMPARE(addHostButton->text(), QStringLiteral("New host"));

    QVERIFY(localization.apply(QStringLiteral("zh_CN")));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    QCOMPARE(addHostButton->text(), QString::fromUtf8("新建主机"));

    QVERIFY(localization.apply(QStringLiteral("en")));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    QCOMPARE(addHostButton->text(), QStringLiteral("New host"));

    // 停在非「主机」页时切换语言，侧栏标题必须跟随当前页（端口转发）而不是被 retranslateUi
    // 硬编码回「主机」，也不能残留上一次语言。
    auto *sidebarTitle = window.findChild<QLabel *>(QStringLiteral("SidebarHeader"));
    QVERIFY(sidebarTitle != nullptr);
    for (QToolButton *navButton : window.findChildren<QToolButton *>()) {
        if (navButton->property("navButton").toBool()
            && navButton->toolTip() == QStringLiteral("Port forwarding")) {
            navButton->setChecked(true);
            break;
        }
    }
    QCOMPARE(sidebarTitle->text(), QStringLiteral("Port forwarding"));
    QVERIFY(localization.apply(QStringLiteral("zh_CN")));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    QCOMPARE(sidebarTitle->text(), QString::fromUtf8("端口转发"));

    QVERIFY(localization.apply(QStringLiteral("en")));
    QCoreApplication::sendPostedEvents(nullptr, QEvent::LanguageChange);
    QCOMPARE(sidebarTitle->text(), QStringLiteral("Port forwarding"));
}

/**
 * @brief 欢迎页应展示最近仍存在的主机，并过滤已删除记录。
 *
 * 无参数、无返回值。使用独立内存数据库，避免污染套件级主机库。
 */
void MainWindowShellTest::welcomePageShowsRecentHostsAndFiltersMissingOnes()
{
    ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    HostRecord kept;
    kept.id = QStringLiteral("recent-kept");
    kept.kind = HostNodeKind::Host;
    kept.name = QStringLiteral("kept-host");
    kept.host = QStringLiteral("192.0.2.21");
    kept.username = QStringLiteral("ops");
    QVERIFY2(database.saveHost(kept, &error), qPrintable(error));

    HostRecord removed = kept;
    removed.id = QStringLiteral("recent-removed");
    removed.name = QStringLiteral("removed-host");
    removed.host = QStringLiteral("192.0.2.22");
    QVERIFY2(database.saveHost(removed, &error), qPrintable(error));

    ConnectionHistoryEntry failed;
    failed.hostId = kept.id;
    failed.connectedAt = QDateTime::currentDateTimeUtc().addSecs(-30);
    failed.succeeded = false;
    failed.error = QStringLiteral("timeout");
    QVERIFY(database.appendConnectionHistory(failed, &error).has_value());

    ConnectionHistoryEntry first = failed;
    first.succeeded = true;
    first.error.clear();
    first.connectedAt = QDateTime::currentDateTimeUtc().addSecs(-20);
    QVERIFY(database.appendConnectionHistory(first, &error).has_value());

    ConnectionHistoryEntry duplicate = first;
    duplicate.connectedAt = QDateTime::currentDateTimeUtc().addSecs(-10);
    QVERIFY(database.appendConnectionHistory(duplicate, &error).has_value());

    ConnectionHistoryEntry gone = first;
    gone.hostId = removed.id;
    gone.connectedAt = QDateTime::currentDateTimeUtc();
    QVERIFY(database.appendConnectionHistory(gone, &error).has_value());
    QVERIFY2(database.removeHost(removed.id, nullptr, &error), qPrintable(error));

    const QList<HostRecord> recent =
        WelcomeWorkspaceWidget::recentSavedHosts(&database, 8, &error);
    QCOMPARE(recent.size(), 1);
    QCOMPARE(recent.constFirst().id, kept.id);

    CredentialVault vault(database);
    MainWindow window(&database, &vault);
    window.resize(1100, 760);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    auto *card = window.findChild<QPushButton *>(QStringLiteral("WelcomeRecentHost_recent-kept"));
    QVERIFY(card != nullptr);
    // 在实际欢迎行上验证悬停动作，不允许子按钮误触发直接连接。
    QVERIFY(card->toolTip().isEmpty());
    auto *chain = card->findChild<QToolButton *>(QStringLiteral("WelcomeChain_recent-kept"));
    auto *remove = card->findChild<QToolButton *>(QStringLiteral("WelcomeRemove_recent-kept"));
    QVERIFY(chain && remove);
    QVERIFY(chain->x() > 0 && chain->geometry().right() < remove->x());
    QTest::mouseMove(card, QPoint(8, 10));
    QTRY_VERIFY(remove->isVisible());
    auto *welcome = window.findChild<WelcomeWorkspaceWidget *>();
    QSignalSpy direct(welcome, &WelcomeWorkspaceWidget::recentHostActivated);
    QSignalSpy viaChain(welcome, &WelcomeWorkspaceWidget::chainRequested);
    // 自动取消跳板选择，不发起网络连接。
    bool opened = false;
    QTimer::singleShot(0, &window, [&opened]() {
        if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget())) {
            opened = dialog->objectName() == QStringLiteral("HostChainConnectDialog");
            dialog->reject();
        }
    });
    QTest::mouseClick(chain, Qt::LeftButton);
    QVERIFY(opened);
    QCOMPARE(viaChain.count(), 1);
    QCOMPARE(direct.count(), 0);
    // 移除同一主机所有旧记录的展示，但保留原始记录和已保存主机。失败重试不应恢复显示。
    const int historySize = database.recentConnections(100).size();
    remove->click();
    QTRY_VERIFY(database.welcomeHosts(10, &error).isEmpty());
    QCOMPARE(database.recentConnections(100).size(), historySize);
    QVERIFY(database.findHost(kept.id).has_value());
    QVERIFY(database.appendConnectionHistory(failed, &error).has_value());
    QVERIFY(database.welcomeHosts(10, &error).isEmpty());
    QVERIFY(database.appendConnectionHistory(first, &error).has_value());
    QCOMPARE(database.welcomeHosts(10, &error).size(), 1);
    QCOMPARE(direct.count(), 0);

    // 直接调整开始页尺寸，避免主窗口与侧栏的最小宽度影响断点验证。
    WelcomeWorkspaceWidget preview(&database);
    preview.resize(950, 450);
    preview.show();
    QVERIFY(QTest::qWaitForWindowExposed(&preview));
    auto *start = preview.findChild<QLabel *>(QStringLiteral("WelcomeStartTitle"));
    auto *recentTitle = preview.findChild<QLabel *>(QStringLiteral("WelcomeRecentTitle"));
    auto *action = preview.findChild<QPushButton *>(QStringLiteral("WelcomeNewConnectionButton"));
    QVERIFY(start && recentTitle && action);
    QCOMPARE(start->y(), recentTitle->y());
    QVERIFY(recentTitle->x() > start->x());
    // 窄屏下保留一整行点击区域，不因分区方向变化而压扁链接。
    preview.resize(480, 450);
    QTRY_VERIFY(recentTitle->y() > action->y());
    QVERIFY(action->height() >= 25);
    QVERIFY(window.findChild<QPushButton *>(QStringLiteral("WelcomeRecentHost_recent-removed"))
            == nullptr);
}

/**
 * @brief 欢迎页应提供新建连接入口，并在探测完成后列出本地终端分区。
 *
 * 无参数、无返回值。探测在后台进行，因此用 QTRY 等待空态或卡片出现。
 */
void MainWindowShellTest::welcomePageOffersNewConnectionAndLocalTerminals()
{
    ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    CredentialVault vault(database);
    MainWindow window(&database, &vault);
    window.resize(1100, 760);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    auto *newConnection =
        window.findChild<QPushButton *>(QStringLiteral("WelcomeNewConnectionButton"));
    QVERIFY(newConnection != nullptr);
    QVERIFY(newConnection->focusPolicy() != Qt::NoFocus);

    auto *localTitle = window.findChild<QLabel *>(QStringLiteral("WelcomeLocalTitle"));
    QVERIFY(localTitle != nullptr);
    QTRY_VERIFY_WITH_TIMEOUT(
        window.findChild<QLabel *>(QStringLiteral("WelcomeLocalEmpty"))->isVisible()
            || !window.findChildren<QPushButton *>(QRegularExpression(QStringLiteral("WelcomeLocalShell_.*")))
                    .isEmpty(),
        8000);
}

/**
 * @brief 重复成功历史不得挤掉更早但仍保存的主机。
 *
 * 无参数、无返回值。先写入主机 B 的成功记录，再写入超过旧固定预取窗口的主机 A 重复
 * 记录；修复后 limit=8 仍应同时返回 A 与 B。
 */
void MainWindowShellTest::recentHostsSurviveDuplicateHistoryPrefetch()
{
    ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));

    HostRecord older;
    older.id = QStringLiteral("recent-older");
    older.kind = HostNodeKind::Host;
    older.name = QStringLiteral("older-host");
    older.host = QStringLiteral("192.0.2.31");
    QVERIFY2(database.saveHost(older, &error), qPrintable(error));

    HostRecord newer = older;
    newer.id = QStringLiteral("recent-newer");
    newer.name = QStringLiteral("newer-host");
    newer.host = QStringLiteral("192.0.2.32");
    QVERIFY2(database.saveHost(newer, &error), qPrintable(error));

    ConnectionHistoryEntry olderSuccess;
    olderSuccess.hostId = older.id;
    olderSuccess.connectedAt = QDateTime::currentDateTimeUtc().addSecs(-120);
    olderSuccess.succeeded = true;
    QVERIFY(database.appendConnectionHistory(olderSuccess, &error).has_value());

    // 旧实现预取 qMax(8 * 6, 24) = 48 条。写入 60 条更新的重复成功记录后，固定窗口里
    // 只会看到 newer，older 会被挤掉。
    for (int index = 0; index < 60; ++index) {
        ConnectionHistoryEntry duplicate;
        duplicate.hostId = newer.id;
        duplicate.connectedAt = QDateTime::currentDateTimeUtc().addSecs(-60 + index);
        duplicate.succeeded = true;
        QVERIFY(database.appendConnectionHistory(duplicate, &error).has_value());
    }

    const QList<HostRecord> recent =
        WelcomeWorkspaceWidget::recentSavedHosts(&database, 8, &error);
    QCOMPARE(recent.size(), 2);
    QCOMPARE(recent.at(0).id, newer.id);
    QCOMPARE(recent.at(1).id, older.id);

    // 追加十台不同主机，验证默认只显示十条，并且设置变化会立即影响已打开的欢迎页。
    for (int i = 0; i < 10; ++i) {
        HostRecord extra = older;
        extra.id = QStringLiteral("limit-%1").arg(i);
        extra.name = extra.id;
        extra.host = QStringLiteral("192.0.2.%1").arg(100 + i);
        QVERIFY2(database.saveHost(extra, &error), qPrintable(error));
        olderSuccess.hostId = extra.id;
        QVERIFY(database.appendConnectionHistory(olderSuccess, &error).has_value());
    }
    CredentialVault vault(database);
    MainWindow window(&database, &vault);
    auto *service = window.findChild<TerminalSettingsService *>();
    QVERIFY(service);
    const QRegularExpression rows(QStringLiteral("^WelcomeRecentHost_"));
    QCOMPARE(window.findChildren<QPushButton *>(rows).size(), 10);
    auto settings = service->currentSettings();
    settings.recentConnectionLimit = 12;
    QVERIFY2(service->save(settings, &error), qPrintable(error));
    QCOMPARE(window.findChildren<QPushButton *>(rows).size(), 12);
}

/**
 * @brief 真实主窗口走完首次向导关闭后，第二次启动不得再弹出。
 *
 * 无参数、无返回值。显式传入 testHarness=false，因为本套件平时不走 main()，也不会
 * 自动调用 scheduleFirstRunConfiguration。模态 exec 期间用定时器点击“暂时跳过”。
 */
void MainWindowShellTest::firstRunWizardClosesAndDoesNotReturnOnSecondLaunch()
{
    ApplicationDatabase database(ApplicationDatabase::inMemoryPath());
    QString error;
    QVERIFY2(database.initialize(&error), qPrintable(error));
    CredentialVault vault(database);

    MainWindow window(&database, &vault);
    window.resize(1100, 760);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));
    QVERIFY(window.findChild<QWidget *>(QStringLiteral("WorkspacePlaceholder")) != nullptr);

    bool sawDialog = false;
    // 模态 exec 会挡住测试函数，必须用重复定时器在嵌套事件循环里等到对话框出现再点跳过。
    // 只发一次 singleShot 的话，若对话框稍晚才创建，测试会卡在 exec 直到套件超时。
    QTimer closer;
    closer.setInterval(50);
    QObject::connect(&closer, &QTimer::timeout, &window, [&window, &sawDialog, &closer]() {
        auto *dialog = window.findChild<QDialog *>(QStringLiteral("FirstRunConfigDialog"));
        if (dialog == nullptr) {
            return;
        }
        sawDialog = true;
        closer.stop();
        auto *skip = dialog->findChild<QPushButton *>(QStringLiteral("FirstRunSkipButton"));
        if (skip != nullptr) {
            QTest::mouseClick(skip, Qt::LeftButton);
        } else {
            dialog->reject();
        }
    });
    closer.start();
    window.scheduleFirstRunConfiguration(false, false, false);
    QTRY_VERIFY_WITH_TIMEOUT(
        database.setting(FirstRunOnboarding::completedSettingKey(), &error).has_value(), 5000);
    closer.stop();
    QVERIFY2(sawDialog, "首次启动没有弹出配置向导");
    QVERIFY(window.findChild<QDialog *>(QStringLiteral("FirstRunConfigDialog")) == nullptr
            || !window.findChild<QDialog *>(QStringLiteral("FirstRunConfigDialog"))->isVisible());

    MainWindow second(&database, &vault);
    second.resize(1100, 760);
    second.show();
    QVERIFY(QTest::qWaitForWindowExposed(&second));
    bool secondSawDialog = false;
    QTimer::singleShot(120, qApp, [&second, &secondSawDialog]() {
        auto *dialog = second.findChild<QDialog *>(QStringLiteral("FirstRunConfigDialog"));
        if (dialog != nullptr && dialog->isVisible()) {
            secondSawDialog = true;
            dialog->reject();
        }
    });
    second.scheduleFirstRunConfiguration(false, false, false);
    QTest::qWait(300);
    QVERIFY2(!secondSawDialog, "完成向导后二次启动仍弹出首次配置");
}

/**
 * @brief 首次配置在设置服务无法写库时必须显示错误，并且 Continue 保持对话框打开。
 *
 * 无参数、无返回值。使用未绑定数据库的设置服务稳定复现保存失败，不依赖文件权限。
 */
void MainWindowShellTest::firstRunDialogShowsVisibleSaveFailure()
{
    TerminalSettingsService settings(nullptr);
    FirstRunConfigDialog dialog(&settings, nullptr);
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));

    auto *continueButton =
        dialog.findChild<QPushButton *>(QStringLiteral("FirstRunContinueButton"));
    auto *errorLabel = dialog.findChild<QLabel *>(QStringLiteral("FirstRunSaveErrorLabel"));
    QVERIFY(continueButton != nullptr);
    QVERIFY(errorLabel != nullptr);
    QVERIFY(!errorLabel->isVisible());

    QTest::mouseClick(continueButton, Qt::LeftButton);
    QVERIFY(dialog.isVisible());
    QVERIFY(errorLabel->isVisible());
    QVERIFY(!errorLabel->text().trimmed().isEmpty());
}

QTEST_MAIN(MainWindowShellTest)

#include "MainWindowShellTest.moc"

void MainWindowShellTest::sidebarPushButtonsShareTheNewHostButtonHeight()
{
    MainWindow window(m_database, m_vault);
    window.resize(1200, 800);
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    // “新建主机”固定 30px 是侧栏动作按钮的基准高度；端口转发的新建/启动/停止等通用
    // QPushButton 以前由 QSS 撑成 38px，和它并排时明显更高。
    int checked = 0;
    for (QPushButton *button : window.findChildren<QPushButton *>()) {
        if (button->property("compactAction").toBool()
            || button->property("segmentButton").toBool()
            || button->property("welcomeAction").toBool()
            || button->property("forwardingRuntimeAction").toBool()) {
            // 端口转发启停按钮是固定 30×30 的图标按钮，sizeHint 会因零内边距小于 30；
            // 欢迎页卡片则必须高于侧栏动作按钮才能放下两行文字。二者都不参加本断言。
            continue;
        }
        ++checked;
        QVERIFY2(button->sizeHint().height() == 30,
                 qPrintable(QStringLiteral("%1 \"%2\" 的高度为 %3，应与新建主机一致为 30")
                                .arg(button->objectName(), button->text())
                                .arg(button->sizeHint().height())));
    }
    QVERIFY(checked > 0);
}
