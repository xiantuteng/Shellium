#pragma once

#include <QApplication>
#include <QColor>
#include <QCursor>
#include <QEvent>
#include <QFont>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPointer>
#include <QRect>
#include <QScreen>
#include <QSize>
#include <QTextDocument>
#include <QTextOption>
#include <QToolTip>
#include <QWidget>
#include <QWindow>
#include <QAbstractTextDocumentLayout>

#include <cmath>
#include <optional>

/**
 * @brief 悬停提示的配色。三个颜色都是“主题表面色”，由主窗口在应用主题时推送。
 *
 * 背景色的不透明度不由调用方决定，统一在 ToolTipBubble 内固定为约 90%，
 * 这样所有页面的提示气泡拥有一致的通透感，文字和描边则始终完全不透明。
 */
struct ToolTipTheme {
    /** @brief 提示正文的默认文字色；富文本里显式指定的颜色仍然优先。 */
    QColor text;
    /** @brief 气泡底色（RGB 部分有效，alpha 会被 ToolTipBubble 覆盖为固定值）。 */
    QColor surface;
    /** @brief 气泡 1px 描边颜色，始终完全不透明。 */
    QColor border;

    /** @brief 比较两份配色是否完全一致，用于避免无意义的重绘。 */
    bool operator==(const ToolTipTheme &other) const
    {
        return text == other.text && surface == other.surface && border == other.border;
    }
};

/**
 * @brief 完全自绘的悬停提示浮窗：独立的透明无边框顶层窗口，用抗锯齿路径绘制圆角。
 *
 * 为什么不再使用 Qt 自带的 QTipLabel 显示：macOS 上它是一个原生 NSWindow，系统会给
 * 窗口矩形补底色、阴影和描边，QSS 的 border-radius 与 setMask 都只能裁掉一部分，
 * 结果是四角露出白色直角底、圆角描边出现断裂和锯齿。这里的浮窗只含一个
 * WA_TranslucentBackground 的纯自绘表面，整块像素完全由 paintEvent 决定，
 * 圆角外侧 alpha 为 0，因此不会再有矩形底。
 *
 * 浮窗只负责“显示”：文字、字体、显示时机与隐藏时机仍来自 Qt 原有提示（见 ToolTipPolicy），
 * 因此延时、移出隐藏、复用与动态模型提示的行为保持不变。浮窗不接受焦点也不接收鼠标输入。
 */
class ToolTipBubble final : public QWidget {
public:
    /** @brief 文字到气泡左右边缘的留白（逻辑像素），多行内容也保持舒展。 */
    static constexpr int PaddingX = 10;
    /** @brief 文字到气泡上下边缘的留白（逻辑像素）。 */
    static constexpr int PaddingY = 6;
    /** @brief 气泡圆角半径（逻辑像素）。 */
    static constexpr qreal CornerRadius = 9.0;
    /** @brief 气泡底色的不透明度，255 的 90% 取整为 230；文字和描边不受影响。 */
    static constexpr int BackgroundAlpha = 230;

    /**
     * @brief 创建一个尚未显示的气泡浮窗。
     *
     * 窗口类型使用 Qt::ToolTip，使 macOS 把它放在应用窗口之上且不激活应用；
     * WindowDoesNotAcceptFocus 与 WindowTransparentForInput 保证它不抢焦点，
     * 也不会因为恰好盖在光标下而截获鼠标，从而引发提示自身的“移出”隐藏。
     * 构造不接收父控件：作为独立顶层窗口，不会被父窗口的样式表或裁剪影响。
     */
    ToolTipBubble()
        : QWidget(nullptr,
                  Qt::ToolTip | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint
                      | Qt::WindowDoesNotAcceptFocus | Qt::WindowTransparentForInput)
    {
        setObjectName(QStringLiteral("ShelliumToolTipBubble"));
        // 透明通道是圆角外侧完全透明的前提；必须在窗口创建前设置，避免 macOS 重建窗口。
        setAttribute(Qt::WA_TranslucentBackground);
        // 应用级样式表不得再给它填充底色，否则矩形底色会重新出现。
        setAttribute(Qt::WA_NoSystemBackground);
        setAutoFillBackground(false);
        // 显示时不激活窗口，保证键盘焦点和窗口激活状态保持原样。
        setAttribute(Qt::WA_ShowWithoutActivating);
        // 提示窗口不应让“最后一个窗口关闭即退出”的判断误以为仍有主窗口。
        setAttribute(Qt::WA_QuitOnClose, false);
        // 让 X11 窗口管理器把它按提示窗口处理（不加装饰、不出现在任务栏）。
        setAttribute(Qt::WA_X11NetWmWindowTypeToolTip);
        m_document.setDocumentMargin(0);
        QTextOption option;
        // 超长无空格片段（路径、哈希）也必须能折行，否则会撑出屏幕。
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        m_document.setDefaultTextOption(option);
    }

    /**
     * @brief 更换配色并在变化时重绘。
     * @param theme 新配色；颜色无效时回退为黑字白底，避免绘制出不可见的提示。
     */
    void setTheme(const ToolTipTheme &theme)
    {
        ToolTipTheme sanitized = theme;
        if (!sanitized.text.isValid()) {
            sanitized.text = QColor(Qt::black);
        }
        if (!sanitized.surface.isValid()) {
            sanitized.surface = QColor(Qt::white);
        }
        if (!sanitized.border.isValid()) {
            sanitized.border = QColor(Qt::gray);
        }
        if (sanitized == m_theme) {
            return;
        }
        m_theme = sanitized;
        update();
    }

    /** @brief 返回当前生效的配色，供测试核对。 */
    ToolTipTheme theme() const { return m_theme; }

    /** @brief 返回自绘文档实际使用的默认字体，避免误用受样式表影响的窗口字体计算行高。 */
    QFont contentFont() const { return m_document.defaultFont(); }

    /**
     * @brief 按 Qt 提示标签的内容重新排版并返回气泡整体尺寸。
     * @param text 提示文字，可能是纯文本（含换行）、HTML 富文本或 Markdown。
     * @param format 文字格式；AutoText 时用 Qt::mightBeRichText 判定，与 QLabel 行为一致。
     * @param font 提示字体（统一使用 16px 逻辑字号）。
     * @param maxTextWidth 文字区域最大宽度（逻辑像素），超出时折行；不含左右留白。
     * @return 气泡的整体尺寸（含留白）。内容、字体与宽度都没有变化时直接复用上次排版，
     *         因为同一个提示标签会在重绘、移动时反复触发同步。
     */
    QSize setContent(const QString &text, Qt::TextFormat format, const QFont &font, int maxTextWidth)
    {
        if (m_contentValid && text == m_text && format == m_format && font == m_font
            && maxTextWidth == m_maxTextWidth) {
            return size();
        }
        m_text = text;
        m_format = format;
        m_font = font;
        m_maxTextWidth = maxTextWidth;
        m_contentValid = true;

        m_document.setDefaultFont(font);
        // 先清空再设置，避免富文本与纯文本切换时残留上一份的块格式。
        m_document.clear();
        if (format == Qt::MarkdownText) {
            m_document.setMarkdown(text);
        } else if (format == Qt::RichText || (format == Qt::AutoText && Qt::mightBeRichText(text))) {
            m_document.setHtml(text);
        } else {
            m_document.setPlainText(text);
        }
        // 先取自然宽度（-1 表示不折行），再按上限收紧；向上取整并多留 1px，
        // 避免舍入误差让最后一个字符被挤到下一行。
        m_document.setTextWidth(-1);
        const qreal naturalWidth = m_document.idealWidth();
        const int textWidth = static_cast<int>(std::ceil(qMin<qreal>(naturalWidth, qMax(1, maxTextWidth)))) + 1;
        m_document.setTextWidth(textWidth);
        const int textHeight = static_cast<int>(std::ceil(m_document.size().height()));

        const QSize bubbleSize(textWidth + 2 * PaddingX, textHeight + 2 * PaddingY);
        if (bubbleSize != size()) {
            resize(bubbleSize);
        }
        update();
        return bubbleSize;
    }

protected:
    /**
     * @brief 抗锯齿绘制圆角底、描边与文字。
     * @param event Qt 提供的重绘区域，这里整块重绘，因此不使用。
     *
     * 先以 Source 模式把整块表面清成全透明，再用 SourceOver 画圆角；圆角外侧因此保持
     * alpha=0。描边路径内缩半个像素，使 1px 线完整落在窗口内，避免边缘被裁出缺口。
     */
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.fillRect(rect(), Qt::transparent);
        painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        QColor background = m_theme.surface;
        background.setAlpha(BackgroundAlpha);
        QColor border = m_theme.border;
        border.setAlpha(255);
        painter.setPen(QPen(border, 1.0));
        painter.setBrush(background);
        const QRectF outline = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        painter.drawRoundedRect(outline, CornerRadius, CornerRadius);

        // 文字完全不透明：默认文字色通过绘制上下文的调色板传入，富文本自带颜色不受影响。
        painter.translate(PaddingX, PaddingY);
        QAbstractTextDocumentLayout::PaintContext context;
        QColor textColor = m_theme.text;
        textColor.setAlpha(255);
        context.palette.setColor(QPalette::Text, textColor);
        context.palette.setColor(QPalette::WindowText, textColor);
        context.clip = QRectF(0, 0, width() - 2 * PaddingX, height() - 2 * PaddingY);
        m_document.documentLayout()->draw(&painter, context);
    }

private:
    /** @brief 承载排版结果的文档；负责纯文本、富文本折行与绘制。 */
    QTextDocument m_document;
    /** @brief 当前配色；默认值只在应用推送配色之前短暂存在。 */
    ToolTipTheme m_theme{QColor(Qt::black), QColor(Qt::white), QColor(Qt::gray)};
    /** @brief 最近一次排版的文字，用于判定是否需要重新排版。 */
    QString m_text;
    /** @brief 最近一次排版的文字格式。 */
    Qt::TextFormat m_format = Qt::AutoText;
    /** @brief 最近一次排版的字体。 */
    QFont m_font;
    /** @brief 最近一次排版的文字最大宽度。 */
    int m_maxTextWidth = 0;
    /** @brief 是否已经排版过；首次调用必须强制排版。 */
    bool m_contentValid = false;
};

/**
 * @brief 应用级悬停提示策略：用自绘浮窗呈现 Qt 的提示内容，并接管位置与字号。
 *
 * 做法是“Qt 管内容与生命周期，自绘浮窗管显示”：
 *  - 所有提示（普通控件 setToolTip、QAbstractItemView 的模型 ToolTipRole、QMenu、
 *    QTabBar 等）最终都经过 QToolTip::showText，创建或复用 Qt 内部的 QTipLabel。
 *    这里不替换 QToolTip，因此显示延时、移出/按键/失焦隐藏、同控件内复用、
 *    富文本等行为全部保留，动态模型提示同样适用；
 *  - 原生 QTipLabel 在 Polish 时被置为完全透明（窗口不透明度 0）、禁用系统阴影并对
 *    输入透明，仍保持 visible 以让 QToolTip::isVisible() 与内部计时器照常工作，
 *    但用户看不到任何原生窗口、矩形底或阴影；
 *  - 标签 Show/Move/Resize/Paint 时把它的文字、字体同步给 ToolTipBubble，
 *    标签隐藏、关闭或销毁时同步隐藏浮窗。
 *
 * 字号固定为 16px，位置紧贴光标并避让屏幕边缘。
 */
class ToolTipPolicy final : public QObject {
    /** 原生提示和自绘文档共用的逻辑像素字号，设备缩放由 Qt 处理。 */
    static constexpr int TipFontPixels = 16;

public:
    /** @brief 提示左上角相对光标热点的偏移，刚好避开标准箭头光标的可见部分。 */
    static constexpr QPoint CursorOffset{2, 20};
    /** @brief 下方放不下而翻到光标上方时，提示底边与热点之间保留的间距。 */
    static constexpr int AboveCursorGap = 6;
    /** @brief 提示文字区域的宽度上限（逻辑像素），长文本在此折行。 */
    static constexpr int MaxTextWidth = 560;

    /**
     * @brief 安装提示策略。
     * @param application 所属 GUI 应用；调用必须发生在 GUI 线程，且应在应用字体确定之后。
     * 策略由应用持有，随应用销毁。
     */
    explicit ToolTipPolicy(QApplication &application)
        : QObject(&application)
    {
        // 沿用应用字体族，统一使用逻辑像素，避免系统默认点数改变提示字号。
        // 高分屏倍率由 Qt 绘制时处理，此处无需再次乘以设备像素比。
        QFont font = QApplication::font();
        font.setPixelSize(TipFontPixels);
        QToolTip::setFont(font);
        // Qt 的淡入/滑入动画会用截图窗口和窗口不透明度动画显示原生标签，
        // 可能让本应透明的原生窗口闪现；动画由自绘浮窗取代，这里关闭并在析构时还原。
        m_hadFadeEffect = QApplication::isEffectEnabled(Qt::UI_FadeTooltip);
        m_hadAnimateEffect = QApplication::isEffectEnabled(Qt::UI_AnimateTooltip);
        QApplication::setEffectEnabled(Qt::UI_FadeTooltip, false);
        QApplication::setEffectEnabled(Qt::UI_AnimateTooltip, false);
        application.installEventFilter(this);
    }

    /**
     * @brief 销毁策略：还原提示动画开关并释放自绘浮窗。
     *
     * 应用退出时 QApplication 可能已先销毁所有顶层窗口，浮窗用 QPointer 持有，
     * 空指针时不会重复释放。
     */
    ~ToolTipPolicy() override
    {
        QApplication::setEffectEnabled(Qt::UI_FadeTooltip, m_hadFadeEffect);
        QApplication::setEffectEnabled(Qt::UI_AnimateTooltip, m_hadAnimateEffect);
        delete m_bubble.data();
    }

    /**
     * @brief 推送主题配色，之后所有悬停提示按该主题绘制。
     * @param theme 文字、表面和描边颜色；背景不透明度由气泡固定为约 90%。
     *
     * 配色保存为进程级状态，主窗口每次应用主题（含深浅切换）都会调用；
     * 下一次提示显示即生效，已显示的提示在下次同步时刷新。
     */
    static void setTheme(const ToolTipTheme &theme) { storedTheme() = theme; }

    /**
     * @brief 当前生效的配色。
     * @return 已推送的主题；从未推送时按应用调色板的明暗推断，保证未接入主题的
     *         对话框或测试也能得到可读的提示。
     */
    static ToolTipTheme theme()
    {
        if (storedTheme().has_value()) {
            return *storedTheme();
        }
        const bool dark = QApplication::palette().color(QPalette::Window).lightness() < 128;
        return dark ? ToolTipTheme{QColor(QStringLiteral("#f0f3fa")),
                                   QColor(QStringLiteral("#21283b")),
                                   QColor(QStringLiteral("#30384f"))}
                    : ToolTipTheme{QColor(QStringLiteral("#1b2230")),
                                   QColor(QStringLiteral("#ffffff")),
                                   QColor(QStringLiteral("#d9e0e4"))};
    }

    /**
     * @brief 清除已推送的主题，恢复按调色板推断；供测试隔离全局状态。
     */
    static void resetTheme() { storedTheme().reset(); }

    /**
     * @brief 计算提示应处的全局位置。
     * @param cursor 光标热点的全局坐标。
     * @param tipSize 提示尺寸。
     * @param available 光标所在屏幕的可用区域；为空时不做边界约束。
     * @return 提示左上角的全局坐标：默认在光标右下方，底部放不下时翻到光标上方，
     *         并水平收进屏幕，不会遮住光标热点。
     */
    static QPoint placement(const QPoint &cursor, const QSize &tipSize, const QRect &available)
    {
        QPoint position = cursor + CursorOffset;
        if (available.isEmpty()) {
            return position;
        }
        if (position.y() + tipSize.height() - 1 > available.bottom()) {
            position.setY(cursor.y() - AboveCursorGap - tipSize.height());
        }
        position.setX(qMin(position.x(), available.right() - tipSize.width() + 1));
        position.setX(qMax(position.x(), available.left()));
        position.setY(qMax(position.y(), available.top()));
        return position;
    }

protected:
    /**
     * @brief 监听 Qt 内部提示标签的生命周期，并驱动自绘浮窗。
     * @param watched 接收事件的对象；只处理 Qt 内部提示标签，其他对象与本策略自己的浮窗一律放行。
     * @param event Qt 分发的事件，不得为空。
     * @return 始终返回 false，不拦截任何事件，保证 Qt 原有提示逻辑完整执行。
     *
     * 新提示在首次显示前触发 Polish，用来配置原生标签；已显示的提示换文字时 Qt 只会
     * move()/resize()/重绘同一标签，因此 Move、Resize、Paint 也要同步。
     * 事件类型先做廉价过滤，因为本过滤器挂在整个应用上，会看到所有控件的事件。
     */
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        const QEvent::Type type = event->type();
        if (type != QEvent::Polish && type != QEvent::Show && type != QEvent::Move
            && type != QEvent::Resize && type != QEvent::Paint && type != QEvent::Hide
            && type != QEvent::Close) {
            return false;
        }
        // Qt 在设置 qtooltip_label 对象名之前就可能触发 Polish，因此先按内部类型识别，
        // 同时保留对象名判断以兼容不同 Qt 版本，避免影响其他自定义悬浮窗。
        auto *label = qobject_cast<QLabel *>(watched);
        if (label == nullptr || !label->isWindow() || label->windowType() != Qt::ToolTip
            || (!label->inherits("QTipLabel")
                && label->objectName() != QLatin1String("qtooltip_label"))) {
            return false;
        }
        switch (type) {
        case QEvent::Polish:
            configureNativeLabel(label);
            break;
        case QEvent::Hide:
        case QEvent::Close:
            // 只响应当前正在代表的标签，避免旧标签延迟隐藏时误关新标签对应的浮窗。
            if (m_label == label) {
                hideBubble();
            }
            break;
        case QEvent::Show:
        case QEvent::Move:
        case QEvent::Resize:
            syncBubble(label, true);
            break;
        default:
            // Paint：文字变化但尺寸与位置不变时 Qt 只会重绘，借此刷新内容；
            // 不强制重新定位，避免无关重绘让已显示的提示跟着光标漂移。
            syncBubble(label, false);
            break;
        }
        return false;
    }

private:
    /**
     * @brief 返回进程级主题存储；用函数内静态变量避免头文件内联变量的初始化顺序问题。
     * @return 可修改的可选主题引用，空表示尚未推送。
     */
    static std::optional<ToolTipTheme> &storedTheme()
    {
        static std::optional<ToolTipTheme> theme;
        return theme;
    }

    /**
     * @brief 让 Qt 原生提示标签保持“存在但不可见”。
     * @param label Qt 内部提示标签，不得为空。
     *
     * 窗口不透明度 0 同时让系统阴影与描边完全消失，且不改变 isVisible()，
     * 所以 QToolTip::isVisible()、复用判定与自动隐藏计时器仍与原生行为一致。
     * 输入透明避免这个不可见窗口恰好覆盖在控件上方时截获鼠标。
     * 必须在首次显示前（Polish）设置，才不会在已显示的原生窗口上重建。
     */
    void configureNativeLabel(QLabel *label)
    {
        label->setWindowFlags(label->windowFlags() | Qt::NoDropShadowWindowHint
                              | Qt::WindowTransparentForInput);
        label->setWindowOpacity(0.0);
    }

    /**
     * @brief 惰性创建并返回唯一的自绘浮窗。
     * @return 浮窗指针；浮窗被应用提前销毁后会重新创建。
     */
    ToolTipBubble *bubble()
    {
        if (m_bubble.isNull()) {
            m_bubble = new ToolTipBubble;
        }
        return m_bubble.data();
    }

    /** @brief 隐藏自绘浮窗；浮窗尚未创建时无操作。 */
    void hideBubble()
    {
        if (!m_bubble.isNull()) {
            m_bubble->hide();
        }
        m_label.clear();
    }

    /**
     * @brief 把原生提示标签的当前内容同步到自绘浮窗并显示。
     * @param label 当前可见的 Qt 提示标签，不得为空。
     * @param reposition true 表示强制按当前光标重新定位（显示、移动、尺寸变化）；
     *        false 仅在浮窗尚未显示或尺寸变化时定位。
     *
     * 标签隐藏、文字为空或尚未可见时只隐藏浮窗。重复调用是幂等的：内容、位置不变则不做任何事。
     */
    void syncBubble(QLabel *label, bool reposition)
    {
        if (!label->isVisible() || label->text().isEmpty()) {
            if (m_label == label) {
                hideBubble();
            }
            return;
        }
        // 新标签接管时重新绑定，并监听其销毁：QTipLabel 通过 deleteLater 回收，
        // 即使没有收到 Hide 也要保证浮窗随之消失。
        if (m_label != label) {
            m_label = label;
            connect(label, &QObject::destroyed, this, [this](QObject *gone) {
                if (m_label.isNull() || m_label.data() == gone) {
                    hideBubble();
                }
            });
        }
        // 窗口不透明度偶发被 Qt 的显示流程重置（如动画或重新创建窗口）时再次压回 0。
        if (label->windowOpacity() > 0.0) {
            label->setWindowOpacity(0.0);
        }

        const QPoint cursor = QCursor::pos();
        const QScreen *screen = QGuiApplication::screenAt(cursor);
        if (screen == nullptr) {
            screen = label->screen();
        }
        const QRect available = screen == nullptr ? QRect() : screen->availableGeometry();
        // 文字宽度上限同时受屏幕约束，窄屏上不会超出可用区域。
        const int screenLimit = available.isEmpty()
            ? MaxTextWidth
            : available.width() - 2 * ToolTipBubble::PaddingX - 16;
        const int maxTextWidth = qMax(120, qMin(MaxTextWidth, screenLimit));

        ToolTipBubble *view = bubble();
        view->setTheme(theme());
        const bool wasVisible = view->isVisible();
        const QSize previousSize = view->size();
        // 应用主题重新加载后，Qt 可能把原生标签恢复为系统提示字号（macOS 上为 11pt）。
        // 保留字体族与字重，在排版之前重新指定像素字号，确保测量和绘制始终使用同一字体。
        QFont contentFont = label->font();
        contentFont.setPixelSize(TipFontPixels);
        const QSize viewSize = view->setContent(label->text(), label->textFormat(),
                                                contentFont, maxTextWidth);
        if (reposition || !wasVisible || viewSize != previousSize) {
            const QPoint target = placement(cursor, viewSize, available);
            view->move(target);
        }
        if (!wasVisible) {
            // 多屏不同缩放比时，先指定所在屏幕再显示，避免先在主屏创建后位移造成模糊。
            if (screen != nullptr && view->windowHandle() != nullptr
                && view->windowHandle()->screen() != screen) {
                view->windowHandle()->setScreen(const_cast<QScreen *>(screen));
            }
            view->show();
        }
    }

    /** @brief 当前提示对应的 Qt 原生标签；为空表示没有提示在显示。 */
    QPointer<QLabel> m_label;
    /** @brief 自绘浮窗；应用退出时可能被提前销毁，故用 QPointer。 */
    QPointer<ToolTipBubble> m_bubble;
    /** @brief 构造前是否启用了提示淡入动画，析构时还原。 */
    bool m_hadFadeEffect = false;
    /** @brief 构造前是否启用了提示滑入动画，析构时还原。 */
    bool m_hadAnimateEffect = false;
};
