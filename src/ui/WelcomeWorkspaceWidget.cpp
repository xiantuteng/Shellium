#include "ui/WelcomeWorkspaceWidget.h"

#include "i18n/Retranslate.h"
#include "storage/ApplicationDatabase.h"
#include "ui/UiIcons.h"

#include <QApplication>
#include <QCoreApplication>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QMetaObject>
#include <QPointer>
#include <QPainter>
#include <QStyleOptionButton>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QToolButton>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QtConcurrent>

namespace {

/** @brief 窄于该宽度时链接改为单列，保证侧栏展开后仍能看清主机名。 */
constexpr int kNarrowWidth = 630;

/** @brief 保持原生按钮键盘与辅助功能行为，按可用宽度绘制链接和同行地址。 */
class WelcomeLink final : public QPushButton {
public:
    using QPushButton::QPushButton;

    /** @brief 为最近主机创建独立点击区。name 为测试标识，symbol 指定图标，返回由本行管理的按钮。 */
    QToolButton *addActionButton(const QString &name, UiIcons::Symbol symbol)
    {
        auto *button = new QToolButton(this);
        button->setProperty("recentAction", true);
        button->setObjectName(name);
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedSize(22, 22);
        button->setIconSize(QSize(16, 16));
        button->setIcon(UiIcons::symbol(button, symbol, palette().color(QPalette::ButtonText)));
        // 关闭按钮预留固定宽度，悬停时出现不会引起地址左右跳动。
        if (symbol == UiIcons::Symbol::Close) {
            m_remove = button;
            button->hide();
        } else {
            m_chain = button;
        }
        return button;
    }

protected:
    /** @brief 鼠标进入整行时显示移除按钮，保留基类的悬停状态处理。 */
    void enterEvent(QEnterEvent *event) override
    {
        QPushButton::enterEvent(event);
        if (m_remove) {
            m_remove->show();
        }
    }

    /** @brief 鼠标离开整行后收起移除按钮，移动到子按钮时仍保留操作入口。 */
    void leaveEvent(QEvent *event) override
    {
        QPushButton::leaveEvent(event);
        if (m_remove) {
            m_remove->hide();
        }
    }

    /** @brief 尺寸变化时按实际显示名称定位跳板按钮，避免其覆盖长名称和右侧删除按钮。 */
    void resizeEvent(QResizeEvent *event) override
    {
        QPushButton::resizeEvent(event);
        if (m_chain && m_remove) {
            const int y = (height() - m_chain->height()) / 2;
            m_chain->move(5 + fontMetrics().horizontalAdvance(visibleName()), y);
            m_remove->move(width() - m_remove->width() - 2, y);
        }
    }

    /** @brief 根据主题和实际行宽绘制链接和同行地址。event 由 Qt 管理，空间不足时省略尾部。 */
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event)
        QStyleOptionButton option;
        initStyleOption(&option);
        // 让样式表负责焦点边框，正文单独绘制以便名称和地址使用不同颜色。
        option.text.clear();
        QPainter painter(this);
        style()->drawControl(QStyle::CE_PushButton, &option, &painter, this);
        QRect area = rect().adjusted(2, 0, -2, 0);
        const QColor link = option.palette.buttonText().color();
        const QString detail = property("address").toString();
        if (!property("hostId").isValid()) {
            // 左栏使用统一的线框图标，颜色随应用主题即时切换。
            const auto symbol = property("newConnection").toBool() ? UiIcons::Symbol::Plus : UiIcons::Symbol::Terminal;
            UiIcons::symbol(this, symbol, link).paint(&painter, area.left(), (height()-18)/2, 18, 18);
            area.adjust(26, 0, 0, 0);
        }
        const QFontMetrics metrics(font());
        const QString name = visibleName();
        if (m_remove) {
            area.adjust(0, 0, -m_remove->width() - 3, 0);
        }
        QFont labelFont = font();
        labelFont.setUnderline(underMouse() || hasFocus());
        painter.setFont(labelFont);
        painter.setPen(link);
        painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter, name);
        // 名称较短时地址紧随其后，保留固定间距；不让长地址扩大整个窗口的最小宽度。
        area.adjust(metrics.horizontalAdvance(name) + (m_chain ? 32 : 14), 0, 0, 0);
        if (!detail.isEmpty() && area.width() > 0) {
            painter.setFont(font());
            painter.setPen(parentWidget()->palette().color(QPalette::WindowText));
            painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter,
                             metrics.elidedText(detail, Qt::ElideRight, area.width()));
        }
    }

private:
    /** @brief 返回按钮定位与绘制共同使用的省略名称，左栏终端不预留主机操作区。 */
    QString visibleName() const
    {
        const int available = m_chain ? (width() - 56) * 3 / 5 : width() - 30;
        return fontMetrics().elidedText(text(), Qt::ElideRight, qMax(0, available));
    }

    /** 仅最近连接行持有这两个子控件；由 Qt 随行释放。 */
    QToolButton *m_chain = nullptr;
    QToolButton *m_remove = nullptr;
};

/** @brief 创建可键盘访问的操作行。parent 管理生命周期，objectName 为测试标识，返回新按钮。 */
WelcomeLink *createWelcomeLink(QWidget *parent, const QString &objectName)
{
    auto *link = new WelcomeLink(parent);
    link->setObjectName(objectName);
    link->setProperty("welcomeAction", true);
    link->setCursor(Qt::PointingHandCursor);
    link->setFocusPolicy(Qt::StrongFocus);
    link->setFixedHeight(29);
    link->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    return link;
}

} // namespace

WelcomeWorkspaceWidget::WelcomeWorkspaceWidget(ApplicationDatabase *database, QWidget *parent)
    : QWidget(parent)
    , m_database(database)
{
    setObjectName(QStringLiteral("WorkspacePlaceholder"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_scrollArea = new QScrollArea(this);
    m_scrollArea->setObjectName(QStringLiteral("WelcomeScrollArea"));
    m_scrollArea->setWidgetResizable(true);
    m_scrollArea->setFrameShape(QFrame::NoFrame);
    m_scrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    auto *content = new QWidget(m_scrollArea);
    auto *layout = new QVBoxLayout(content);
    // 内容从左上角开始，标题与操作区共用左边界。
    content->setObjectName(QStringLiteral("WelcomeContent"));
    layout->setContentsMargins(48, 40, 48, 32);
    layout->setSpacing(5);

    m_titleLabel = new QLabel(QStringLiteral("Shellium"), content);
    m_titleLabel->setObjectName(QStringLiteral("WorkspacePlaceholderTitle"));
    m_titleLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->addWidget(m_titleLabel);

    m_hintLabel = new QLabel(content);
    m_hintLabel->setObjectName(QStringLiteral("WorkspacePlaceholderHint"));
    m_hintLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_hintLabel->setWordWrap(true);
    layout->addWidget(m_hintLabel);

    layout->addSpacing(20);
    // 两栏顶部对齐，左侧操作区稍窄，为右侧主机名和连接地址预留空间。
    m_sections = new QBoxLayout(QBoxLayout::LeftToRight);
    m_sections->setSpacing(30);
    layout->addLayout(m_sections);
    auto *start = new QVBoxLayout;
    auto *recent = new QVBoxLayout;
    start->setSpacing(3);
    recent->setSpacing(0);
    m_sections->addLayout(start, 4);
    m_sections->addLayout(recent, 5);
    auto *startTitle = new QLabel(content);
    startTitle->setObjectName(QStringLiteral("WelcomeStartTitle"));
    start->addWidget(startTitle);
    start->addSpacing(4);
    m_newConnectionButton = createWelcomeLink(content, QStringLiteral("WelcomeNewConnectionButton"));
    m_newConnectionButton->setProperty("newConnection", true);
    connect(m_newConnectionButton, &QPushButton::clicked, this, [this]() {
        emit newConnectionRequested();
    });
    start->addWidget(m_newConnectionButton);
    start->addSpacing(12);

    m_recentTitle = new QLabel(content);
    m_recentTitle->setObjectName(QStringLiteral("WelcomeRecentTitle"));
    recent->addWidget(m_recentTitle);
    recent->addSpacing(7);

    m_recentEmpty = new QLabel(content);
    m_recentEmpty->setObjectName(QStringLiteral("WelcomeRecentEmpty"));
    m_recentEmpty->setWordWrap(true);
    recent->addWidget(m_recentEmpty);

    m_recentGrid = new QWidget(content);
    m_recentGrid->setObjectName(QStringLiteral("WelcomeRecentGrid"));
    auto *recentLayout = new QGridLayout(m_recentGrid);
    recentLayout->setContentsMargins(0, 0, 0, 0);
    recentLayout->setHorizontalSpacing(12);
    recentLayout->setVerticalSpacing(0);
    recent->addWidget(m_recentGrid);

    m_localTitle = new QLabel(content);
    m_localTitle->setObjectName(QStringLiteral("WelcomeLocalTitle"));
    start->addWidget(m_localTitle);

    m_localEmpty = new QLabel(content);
    m_localEmpty->setObjectName(QStringLiteral("WelcomeLocalEmpty"));
    m_localEmpty->setWordWrap(true);
    start->addWidget(m_localEmpty);

    m_localGrid = new QWidget(content);
    m_localGrid->setObjectName(QStringLiteral("WelcomeLocalGrid"));
    auto *localLayout = new QGridLayout(m_localGrid);
    localLayout->setContentsMargins(0, 0, 0, 0);
    localLayout->setHorizontalSpacing(12);
    localLayout->setVerticalSpacing(3);
    start->addWidget(m_localGrid);

    start->addStretch();
    recent->addStretch();
    layout->addStretch(1);
    m_scrollArea->setWidget(content);
    rootLayout->addWidget(m_scrollArea);

    i18n::onRetranslate(this, [this, startTitle]() {
        startTitle->setText(tr("Start"));
        m_hintLabel->setText(tr("Reconnect a recent host, start a detected local terminal, or create a new connection."));
        m_newConnectionButton->setText(tr("New connection"));
        m_recentTitle->setText(tr("Recent connections"));
        m_recentEmpty->setText(tr("No recent connections yet. Connect to a saved host and it will appear here."));
        m_localTitle->setText(tr("Local terminals"));
        if (!m_localShellsReady) {
            m_localEmpty->setText(tr("Detecting local terminals…"));
        } else if (m_localShells.isEmpty()) {
            m_localEmpty->setText(tr("No local terminals were detected."));
        }
        rebuildRecentHosts();
        rebuildLocalShells();
    });

    startLocalShellDetection();
}

/**
 * @brief 按当前数据库与探测结果刷新两个分区。
 *
 * 无参数、无返回值。必须在 GUI 线程调用。本地 Shell 尚未探测完成时只刷新最近连接。
 */
void WelcomeWorkspaceWidget::refresh()
{
    rebuildRecentHosts();
    rebuildLocalShells();
}

/**
 * @brief 设置当前默认本地终端 id，并立即重绘本地分区。
 * @param profileId 持久化的稳定 id；空白表示尚未选择。
 *
 * 无返回值。只改展示，不写数据库。
 */
void WelcomeWorkspaceWidget::setDefaultLocalShellId(const QString &profileId)
{
    m_defaultLocalShellId = profileId.trimmed();
    rebuildLocalShells();
}

/**
 * @brief 返回最近一次成功探测到的本地终端列表。
 * @return 档案副本；探测尚未完成时可能为空。
 */
QList<LocalShellProfile> WelcomeWorkspaceWidget::detectedLocalShells() const
{
    return m_localShells;
}

/**
 * @brief 从连接历史收集仍存在的保存主机，按最近成功时间去重。
 * @param database 已初始化数据库。
 * @param limit 最多返回的主机数量。
 * @param errorMessage 查询失败时接收原因；可为空。
 * @return 仍可连接的主机记录；失败或没有记录时返回空列表。
 *
 * 由数据库按主机过滤已移除的历史，确保较早的其他主机能够补足展示数量。
 */
QList<HostRecord> WelcomeWorkspaceWidget::recentSavedHosts(ApplicationDatabase *database,
                                                           const int limit,
                                                           QString *errorMessage)
{
    return database ? database->welcomeHosts(limit, errorMessage) : QList<HostRecord>{};
}

/**
 * @brief 按事件 event 中的宽度调整分区，不触发数据库查询或终端探测。
 */
void WelcomeWorkspaceWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const bool narrow = event->size().width() < kNarrowWidth;
    // 单列时不能沿用横排宽度比例，否则较长的终端列表会被压缩到不足一行。
    m_sections->setStretch(0, narrow ? 0 : 4);
    m_sections->setStretch(1, narrow ? 0 : 5);
    m_sections->setDirection(narrow ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    const int margin = narrow ? 20 : qBound(36, width() / 16, 90);
    m_scrollArea->widget()->layout()->setContentsMargins(margin, narrow ? 24 : 40, margin, 32);
}

/**
 * @brief 重建最近连接链接。
 *
 * 无参数、无返回值。必须在 GUI 线程调用。查询失败时展示空态，不弹出模态框。
 */
void WelcomeWorkspaceWidget::rebuildRecentHosts()
{
    auto *grid = qobject_cast<QGridLayout *>(m_recentGrid->layout());
    if (grid == nullptr) {
        return;
    }
    while (QLayoutItem *item = grid->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    QString error;
    const QList<HostRecord> hosts = recentSavedHosts(m_database, m_recentLimit, &error);
    m_recentEmpty->setVisible(hosts.isEmpty());
    m_recentGrid->setVisible(!hosts.isEmpty());
    if (hosts.isEmpty()) {
        return;
    }

    int index = 0;
    for (const HostRecord &host : hosts) {
        auto *card = createWelcomeLink(m_recentGrid,
                                       QStringLiteral("WelcomeRecentHost_%1").arg(host.id));
        const QString title = host.name.trimmed().isEmpty() ? host.host : host.name;
        const QString subtitle = host.username.trimmed().isEmpty()
            ? host.host
            : QStringLiteral("%1@%2").arg(host.username, host.host);
        // 地址仅作为辅助信息，整行都可点击；完整内容同时提供给读屏器。
        card->setText(title);
        card->setProperty("address", subtitle);
        card->setAccessibleDescription(subtitle);
        // 行和图标均不设置悬浮提示；读屏器可通过无障碍名称区分直连、跳板和移除。
        auto *chain = card->addActionButton(QStringLiteral("WelcomeChain_") + host.id, UiIcons::Symbol::Connect);
        chain->setAccessibleName(QCoreApplication::translate("HostManagerWidget", "Connect via Host Chain…"));
        auto *remove = card->addActionButton(QStringLiteral("WelcomeRemove_") + host.id, UiIcons::Symbol::Close);
        remove->setAccessibleName(tr("Remove from recent connections"));
        connect(chain, &QToolButton::clicked, this, [this, id = host.id]() {
            emit chainRequested(id);
        });
        // 延迟到点击事件返回后重建列表，避免同步释放正在分发鼠标事件的按钮。
        connect(remove, &QToolButton::clicked, this, [this, id = host.id]() {
            QString reason;
            if (!m_database->dismissWelcomeHost(id, &reason)) {
                QMessageBox::warning(this, tr("Recent connections"), reason);
                return;
            }
            rebuildRecentHosts();
        }, Qt::QueuedConnection);
        card->setProperty("hostId", host.id);
        connect(card, &QPushButton::clicked, this, [this, hostId = host.id]() {
            emit recentHostActivated(hostId);
        });
        grid->addWidget(card, index, 0);
        ++index;
    }
}

/**
 * @brief 用当前探测结果重建本地终端链接。
 *
 * 无参数、无返回值。必须在 GUI 线程调用。探测未完成时只显示“正在检测”。
 */
void WelcomeWorkspaceWidget::rebuildLocalShells()
{
    auto *grid = qobject_cast<QGridLayout *>(m_localGrid->layout());
    if (grid == nullptr) {
        return;
    }
    while (QLayoutItem *item = grid->takeAt(0)) {
        delete item->widget();
        delete item;
    }

    if (!m_localShellsReady) {
        m_localEmpty->setVisible(true);
        m_localEmpty->setText(tr("Detecting local terminals…"));
        m_localGrid->setVisible(false);
        return;
    }
    m_localEmpty->setVisible(m_localShells.isEmpty());
    m_localGrid->setVisible(!m_localShells.isEmpty());
    if (m_localShells.isEmpty()) {
        m_localEmpty->setText(tr("No local terminals were detected."));
        return;
    }

    int index = 0;
    for (const LocalShellProfile &profile : m_localShells) {
        auto *card = createWelcomeLink(m_localGrid,
                                       QStringLiteral("WelcomeLocalShell_%1").arg(profile.id));
        QString label = profile.displayName;
        if (profile.id == m_defaultLocalShellId) {
            // 默认标识同行展示，程序完整路径保留在悬浮提示中。
            label += QStringLiteral("  ·  ") + tr("Default");
        }
        card->setText(label);
        card->setToolTip(profile.program);
        card->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(card, &QPushButton::clicked, this, [this, id = profile.id]() {
            emit localShellActivated(id);
        });
        connect(card, &QWidget::customContextMenuRequested, this, [this, card, id = profile.id](const QPoint &pos) {
            QMenu menu(card);
            QAction *setDefault = menu.addAction(tr("Set as default local terminal"));
            if (menu.exec(card->mapToGlobal(pos)) == setDefault) {
                emit defaultLocalShellRequested(id);
            }
        });
        grid->addWidget(card, index, 0);
        ++index;
    }
}

/**
 * @brief 启动一次后台本地 Shell 探测。
 *
 * 无参数、无返回值。工作线程只调用 detect()，不得触碰 QWidget 或 QPointer。结果排队
 * 回到应用对象后，再由 GUI 线程按代次决定是否采纳，避免窗口销毁后改控件。
 */
void WelcomeWorkspaceWidget::startLocalShellDetection()
{
    const int generation = ++m_detectGeneration;
    m_localShellsReady = false;
    rebuildLocalShells();

    // 探测会访问磁盘并可能等待 wsl.exe，必须离开 GUI 线程。代次用于丢弃窗口已销毁或
    // 重复刷新后迟到的结果，避免在已释放的欢迎页上改控件。
    QPointer<WelcomeWorkspaceWidget> guard(this);
    (void)QtConcurrent::run([guard, generation]() {
        const QList<LocalShellProfile> profiles = LocalShellCatalog::detect();
        // QPointer 不能在工作线程读写。先把结果投递到应用对象，再由 GUI 线程检查窗口是否
        // 还活着；欢迎页若已销毁，排队回调只会空转，不会解引用已释放的控件。
        QCoreApplication *application = QCoreApplication::instance();
        if (application == nullptr) {
            return;
        }
        QMetaObject::invokeMethod(
            application,
            [guard, generation, profiles]() {
                if (guard.isNull() || generation != guard->m_detectGeneration) {
                    return;
                }
                guard->m_localShells = profiles;
                guard->m_localShellsReady = true;
                guard->rebuildLocalShells();
            },
            Qt::QueuedConnection);
    });
}
