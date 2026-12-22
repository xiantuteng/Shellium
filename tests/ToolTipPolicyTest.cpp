#include "ui/ToolTipPolicy.h"

#include <QHelpEvent>
#include <QImage>
#include <QListWidget>
#include <QPushButton>
#include <QStandardItemModel>
#include <QTreeView>
#include <QVBoxLayout>
#include <QtTest>

namespace {

/** @brief 返回 Qt 内部当前的原生提示标签；不存在时返回空指针。 */
QWidget *toolTipLabel()
{
    for (QWidget *widget : QApplication::topLevelWidgets()) {
        if (widget->objectName() == QLatin1String("qtooltip_label")) {
            return widget;
        }
    }
    return nullptr;
}

/** @brief 返回策略创建的自绘浮窗；尚未创建时返回空指针。 */
ToolTipBubble *bubbleWindow()
{
    for (QWidget *widget : QApplication::topLevelWidgets()) {
        // 对象名唯一标识策略创建的浮窗，因此向下转换是安全的。
        if (widget->objectName() == QLatin1String("ShelliumToolTipBubble")) {
            return static_cast<ToolTipBubble *>(widget);
        }
    }
    return nullptr;
}

/** @brief 按策略对当前光标与浮窗尺寸计算期望位置。 */
QPoint expectedPlacement(const QWidget *bubble)
{
    const QPoint cursor = QCursor::pos();
    const QScreen *screen = QGuiApplication::screenAt(cursor);
    if (screen == nullptr) {
        screen = bubble->screen();
    }
    return ToolTipPolicy::placement(
        cursor, bubble->size(), screen == nullptr ? QRect() : screen->availableGeometry());
}

/**
 * @brief 在图像中查找与目标色几乎一致且完全不透明的像素，用来确认文字未被背景透明度稀释。
 * @param image 浮窗截图。
 * @param color 期望的文字色。
 * @return 找到返回 true。字形抗锯齿边缘不满足条件，只有笔画内部像素会命中。
 */
bool containsOpaquePixel(const QImage &image, const QColor &color)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.alpha() == 255 && qAbs(pixel.red() - color.red()) <= 2
                && qAbs(pixel.green() - color.green()) <= 2
                && qAbs(pixel.blue() - color.blue()) <= 2) {
                return true;
            }
        }
    }
    return false;
}

/** @brief 给控件投递一次真实的 QEvent::ToolTip，走 Qt 控件自己的提示分发路径。 */
void sendToolTipEvent(QWidget *widget, const QPoint &localPos)
{
    QHelpEvent event(QEvent::ToolTip, localPos, widget->mapToGlobal(localPos));
    QApplication::sendEvent(widget, &event);
}

} // namespace

/** @brief 验证悬停提示由自绘浮窗呈现：透明圆角、约 90% 底色、16px 字号、原生窗口不可见。 */
class ToolTipPolicyTest final : public QObject {
    Q_OBJECT
private slots:
    /** @brief 每个用例结束后清理提示与全局主题，避免用例之间互相污染。 */
    void cleanup()
    {
        QToolTip::hideText();
        ToolTipPolicy::resetTheme();
        qApp->setStyleSheet(QString());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    }

    /** @brief 纯几何：默认在光标右下方，底部或右侧放不下时翻转/收回，不越过屏幕。 */
    void placementStaysNextToCursor()
    {
        const QRect screen(0, 0, 1000, 800);
        const QSize tip(200, 40);

        QCOMPARE(ToolTipPolicy::placement(QPoint(300, 300), tip, screen),
                 QPoint(300, 300) + ToolTipPolicy::CursorOffset);

        // 底部放不下：整块提示翻到光标上方，且不压住热点。
        const QPoint nearBottom = ToolTipPolicy::placement(QPoint(300, 790), tip, screen);
        QCOMPARE(nearBottom.y(), 790 - ToolTipPolicy::AboveCursorGap - tip.height());
        QVERIFY(nearBottom.y() + tip.height() <= 790);

        // 右侧放不下：水平收进屏幕，右边缘贴齐可用区域。
        const QPoint nearRight = ToolTipPolicy::placement(QPoint(950, 300), tip, screen);
        QCOMPARE(nearRight.x() + tip.width() - 1, screen.right());

        // 非零原点的副屏同样以其可用区域为界。
        const QRect secondary(-1200, 100, 1200, 700);
        const QPoint onSecondary = ToolTipPolicy::placement(QPoint(-1199, 150), tip, secondary);
        QVERIFY(secondary.contains(QRect(onSecondary, tip)));
    }

    /**
     * @brief 真实 QToolTip：自绘浮窗接管显示，原生标签保持透明，字号固定为 16px。
     *
     * 覆盖新建与复用两条路径，并检查圆角外侧像素 alpha 为 0、底色 alpha 为 230、
     * 文字像素完全不透明。未安装策略时找不到浮窗，断言会失败。
     */
    void realToolTipUsesCustomBubble()
    {
        // 与应用主题一样存在 QToolTip 样式规则，确认样式表既不会把字号重置回平台默认，
        // 也不会让浮窗重新出现矩形底色。
        qApp->setStyleSheet(QStringLiteral(
            "QWidget { background: #ffffff; }"
            "QToolTip { color: #222; background: #fff; border: 1px solid #ccc; padding: 5px; }"));
        ToolTipPolicy policy(*qApp);
        const ToolTipTheme theme{QColor("#1b2230"), QColor("#ffffff"), QColor("#d9e0e4")};
        ToolTipPolicy::setTheme(theme);

        QWidget host;
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        QToolTip::showText(QCursor::pos(), QStringLiteral("grokbot@8.148.83.73:50022"), &host);
        QTRY_VERIFY(toolTipLabel() != nullptr && toolTipLabel()->isVisible());
        QWidget *label = toolTipLabel();
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());

        // 原生标签仍存在（Qt 的计时与复用逻辑依赖它），但必须完全透明、无阴影、不接收输入。
        QVERIFY(QToolTip::isVisible());
        QCOMPARE(label->windowOpacity(), 0.0);
        QVERIFY(label->windowFlags().testFlag(Qt::NoDropShadowWindowHint));
        QVERIFY(label->windowFlags().testFlag(Qt::WindowTransparentForInput));

        // 浮窗：独立无边框透明窗口，位置遵循策略，字号为 16px。
        QVERIFY(bubble->windowFlags().testFlag(Qt::FramelessWindowHint));
        QVERIFY(bubble->windowFlags().testFlag(Qt::WindowDoesNotAcceptFocus));
        QVERIFY(bubble->testAttribute(Qt::WA_TranslucentBackground));
        QCOMPARE(bubble->pos(), expectedPlacement(bubble));
        // 同时核对原生标签和实际显示的浮窗，防止排版时回退到系统字号。
        QCOMPARE(label->font().pixelSize(), 16);
        QCOMPARE(bubble->contentFont().pixelSize(), 16);

        const QImage image = bubble->grab().toImage();
        const qreal ratio = image.devicePixelRatio();
        // 四角在圆角之外，必须完全透明；这是用户截图里“白色直角底”的直接回归点。
        QCOMPARE(image.pixelColor(0, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(image.width() - 1, 0).alpha(), 0);
        QCOMPARE(image.pixelColor(0, image.height() - 1).alpha(), 0);
        QCOMPARE(image.pixelColor(image.width() - 1, image.height() - 1).alpha(), 0);
        // 左侧留白区域是纯底色：约 90% 不透明，RGB 与主题表面色一致。
        const QColor background = image.pixelColor(qRound(4 * ratio), image.height() / 2);
        QCOMPARE(background.alpha(), ToolTipBubble::BackgroundAlpha);
        QVERIFY(qAbs(background.red() - 255) <= 1);
        QVERIFY(qAbs(background.green() - 255) <= 1);
        QVERIFY(qAbs(background.blue() - 255) <= 1);
        // 描边顶边中点完全不透明，说明圆角描边没有断裂。
        QCOMPARE(image.pixelColor(image.width() / 2, 0).alpha(), 255);
        QCOMPARE(image.pixelColor(0, image.height() / 2).alpha(), 255);
        // 文字完全不透明，不被背景透明度稀释。
        QVERIFY(containsOpaquePixel(image, theme.text));

        // 已显示的提示换文字时 Qt 只复用同一个标签，浮窗应同步变高并重新定位。
        const int singleLineHeight = bubble->height();
        QToolTip::showText(QCursor::pos(),
                           QStringLiteral("grokbot@8.148.83.73:50022\nSystem: Debian 13"),
                           &host);
        QCOMPARE(toolTipLabel(), label);
        QCOMPARE(bubbleWindow(), bubble);
        QTRY_VERIFY(bubble->height() > singleLineHeight);
        QCOMPARE(bubble->pos(), expectedPlacement(bubble));
        QCOMPARE(bubble->grab().toImage().pixelColor(0, 0).alpha(), 0);
        QCOMPARE(label->windowOpacity(), 0.0);
    }

    /** @brief 富文本多行内容：粗体与换行被排版，浮窗尺寸随内容增长。 */
    void richTextIsLaidOut()
    {
        ToolTipPolicy policy(*qApp);
        QWidget host;
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        QToolTip::showText(QCursor::pos(), QStringLiteral("<b>Host</b>"), &host);
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());
        const QSize oneLine = bubble->size();

        QToolTip::showText(QCursor::pos(),
                           QStringLiteral("<b>Host</b><br>root@192.0.2.1:22<br><i>Debian 13</i>"),
                           &host);
        QTRY_VERIFY(bubble->height() > oneLine.height());
        QVERIFY(bubble->width() > oneLine.width());
    }

    /** @brief 超长文本被折行到宽度上限内，不会撑出屏幕。 */
    void longTextWrapsAtMaximumWidth()
    {
        ToolTipPolicy policy(*qApp);
        QWidget host;
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        QToolTip::showText(QCursor::pos(), QString(400, QLatin1Char('x')), &host);
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());
        QVERIFY(bubble->width() <= ToolTipPolicy::MaxTextWidth + 2 * ToolTipBubble::PaddingX + 2);
        // 单个超长片段也要折成多行。
        QVERIFY(bubble->height() > 2 * ToolTipBubble::PaddingY + QFontMetrics(bubble->contentFont()).height() * 2);
    }

    /** @brief 深色主题推送后，浮窗用深色表面与浅色文字绘制，底色仍为 230。 */
    void darkThemeColorsApply()
    {
        ToolTipPolicy policy(*qApp);
        const ToolTipTheme dark{QColor("#f0f3fa"), QColor("#21283b"), QColor("#30384f")};
        ToolTipPolicy::setTheme(dark);
        QWidget host;
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        QToolTip::showText(QCursor::pos(), QStringLiteral("Shellium  ·  SSH"), &host);
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());
        QCOMPARE(bubble->theme().surface, dark.surface);
        const QImage image = bubble->grab().toImage();
        const QColor background = image.pixelColor(qRound(4 * image.devicePixelRatio()), image.height() / 2);
        QCOMPARE(background.alpha(), 230);
        QVERIFY(qAbs(background.red() - dark.surface.red()) <= 1);
        QVERIFY(qAbs(background.green() - dark.surface.green()) <= 1);
        QVERIFY(qAbs(background.blue() - dark.surface.blue()) <= 1);
        QVERIFY(containsOpaquePixel(image, dark.text));
    }

    /** @brief 普通控件 setToolTip 经 Qt 的 ToolTip 事件触发，浮窗显示控件文字；移出后隐藏。 */
    void ordinaryWidgetToolTipShowsAndHides()
    {
        ToolTipPolicy policy(*qApp);
        QWidget host;
        auto *layout = new QVBoxLayout(&host);
        auto *button = new QPushButton(QStringLiteral("Button"), &host);
        button->setToolTip(QStringLiteral("Workspace"));
        layout->addWidget(button);
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        sendToolTipEvent(button, button->rect().center());
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());
        QVERIFY(QToolTip::isVisible());
        QCOMPARE(QToolTip::text(), QStringLiteral("Workspace"));

        // 鼠标离开控件后，Qt 会按自己的延时隐藏提示，浮窗必须随之隐藏。
        QEvent leave(QEvent::Leave);
        QApplication::sendEvent(button, &leave);
        QApplication::sendEvent(&host, &leave);
        QTRY_VERIFY_WITH_TIMEOUT(!bubble->isVisible(), 3000);
        QVERIFY(!QToolTip::isVisible());
    }

    /** @brief 列表与树视图依据模型 ToolTipRole 动态提示；不同行文字不同，浮窗内容跟随。 */
    void itemViewDynamicToolTips()
    {
        ToolTipPolicy policy(*qApp);
        QStandardItemModel model;
        auto *first = new QStandardItem(QStringLiteral("alpha"));
        first->setToolTip(QStringLiteral("First dynamic tip"));
        auto *second = new QStandardItem(QStringLiteral("beta"));
        second->setToolTip(QStringLiteral("Second dynamic tip\nwith two lines"));
        model.appendRow(first);
        model.appendRow(second);
        QTreeView view;
        view.setModel(&model);
        view.resize(300, 200);
        view.show();
        QVERIFY(QTest::qWaitForWindowExposed(&view));

        sendToolTipEvent(view.viewport(), view.visualRect(first->index()).center());
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());
        QCOMPARE(QToolTip::text(), QStringLiteral("First dynamic tip"));
        const int firstHeight = bubble->height();

        sendToolTipEvent(view.viewport(), view.visualRect(second->index()).center());
        QTRY_COMPARE(QToolTip::text(), QStringLiteral("Second dynamic tip\nwith two lines"));
        QTRY_VERIFY(bubble->height() > firstHeight);
        QVERIFY(bubble->isVisible());
    }

    /** @brief 浮窗不抢焦点：显示提示前后活动窗口与焦点控件保持不变。 */
    void bubbleDoesNotStealFocus()
    {
        ToolTipPolicy policy(*qApp);
        QWidget host;
        auto *edit = new QPushButton(QStringLiteral("focus"), &host);
        edit->setFocusPolicy(Qt::StrongFocus);
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        edit->setFocus();
        QWidget *activeBefore = QApplication::activeWindow();
        QWidget *focusBefore = QApplication::focusWidget();

        QToolTip::showText(QCursor::pos(), QStringLiteral("Tip"), &host);
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());
        QVERIFY(bubble->testAttribute(Qt::WA_ShowWithoutActivating));
        QVERIFY(!bubble->isActiveWindow());
        QCOMPARE(QApplication::activeWindow(), activeBefore);
        QCOMPARE(QApplication::focusWidget(), focusBefore);
    }

    /** @brief 隐藏文字（空文本）立即隐藏浮窗，原生提示销毁后也不残留。 */
    void hideTextHidesBubble()
    {
        ToolTipPolicy policy(*qApp);
        QWidget host;
        host.resize(300, 200);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        QToolTip::showText(QCursor::pos(), QStringLiteral("Tip"), &host);
        ToolTipBubble *bubble = bubbleWindow();
        QVERIFY(bubble != nullptr);
        QTRY_VERIFY(bubble->isVisible());

        QToolTip::hideText();
        QTRY_VERIFY(!bubble->isVisible());
        QVERIFY(!QToolTip::isVisible());

        // 再次显示：浮窗被复用而不是新建。
        QToolTip::showText(QCursor::pos(), QStringLiteral("Tip again"), &host);
        QTRY_VERIFY(bubble->isVisible());
        QCOMPARE(bubbleWindow(), bubble);
    }
};

QTEST_MAIN(ToolTipPolicyTest)
#include "ToolTipPolicyTest.moc"
