#include "ui/FirstRunConfigDialog.h"

#include "i18n/LocalizationService.h"
#include "i18n/Retranslate.h"
#include "settings/BundledFonts.h"
#include "settings/TerminalSettings.h"
#include "ui/SettingsWidgets.h"
#include "ui/UiIcons.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QMetaObject>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QtConcurrent>

/**
 * @brief 创建首次配置对话框并立即按当前设置填充控件。
 * @param settingsService 应用级设置服务，不可为空，生命周期覆盖本对话框。
 * @param localization 语言服务；可为空，此时只保存语言偏好而不立即装载翻译器。
 * @param parent Qt 父窗口。
 *
 * 构造结束后会启动后台本地终端探测。所有控件变更都会立刻尝试写入设置；失败时在
 * 对话框内显示原因，而不是静默丢弃。
 */
FirstRunConfigDialog::FirstRunConfigDialog(TerminalSettingsService *settingsService,
                                           LocalizationService *localization,
                                           QWidget *parent)
    : QDialog(parent)
    , m_settingsService(settingsService)
    , m_localization(localization)
{
    Q_ASSERT(m_settingsService != nullptr);
    setObjectName(QStringLiteral("FirstRunConfigDialog"));
    setModal(true);
    resize(520, 460);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 20);
    layout->setSpacing(14);

    m_titleLabel = new QLabel(this);
    m_titleLabel->setObjectName(QStringLiteral("FirstRunTitle"));
    layout->addWidget(m_titleLabel);

    m_subtitleLabel = new QLabel(this);
    m_subtitleLabel->setObjectName(QStringLiteral("FirstRunSubtitle"));
    m_subtitleLabel->setWordWrap(true);
    layout->addWidget(m_subtitleLabel);

    auto *languageCard = new SettingsCard([this]() { return tr("Interface language"); }, this);
    m_languageSelector = new QComboBox(languageCard);
    m_languageSelector->setObjectName(QStringLiteral("FirstRunLanguageSelector"));
    UiIcons::modernizePopup(m_languageSelector);
    for (const LanguageOption &option : LocalizationService::availableLanguages()) {
        m_languageSelector->addItem(option.nativeName, option.code);
    }
    languageCard->addRow([this]() { return tr("Display language"); }, m_languageSelector);
    layout->addWidget(languageCard);

    auto *themeCard = new SettingsCard([this]() { return tr("App theme"); }, this);
    m_themeSelector = new SegmentedControl(themeCard);
    m_themeSelector->setObjectName(QStringLiteral("FirstRunThemeSelector"));
    m_themeSelector->addSegment([this]() { return tr("Follow System"); },
                                static_cast<int>(ThemeMode::FollowSystem));
    m_themeSelector->addSegment([this]() { return tr("Light"); }, static_cast<int>(ThemeMode::Light));
    m_themeSelector->addSegment([this]() { return tr("Dark"); }, static_cast<int>(ThemeMode::Dark));
    themeCard->addRow([this]() { return tr("Interface appearance"); }, m_themeSelector);
    layout->addWidget(themeCard);

    auto *terminalCard = new SettingsCard([this]() { return tr("Terminal"); }, this);
    m_fontCombo = new QComboBox(terminalCard);
    m_fontCombo->setObjectName(QStringLiteral("FirstRunFontCombo"));
    UiIcons::modernizePopup(m_fontCombo);
    const QStringList bundled = BundledFonts::registerAll();
    for (const QString &family : bundled) {
        m_fontCombo->addItem(family, family);
    }
    const QStringList installed = QFontDatabase::families();
    for (const QString &family : TerminalSettings::recommendedFontFamilies()) {
        if (installed.contains(family) && m_fontCombo->findData(family) < 0) {
            m_fontCombo->addItem(family, family);
        }
    }
    m_fontSizeSpin = new QSpinBox(terminalCard);
    m_fontSizeSpin->setObjectName(QStringLiteral("FirstRunFontSizeSpin"));
    m_fontSizeSpin->setRange(6, 72);
    m_shellSelector = new QComboBox(terminalCard);
    m_shellSelector->setObjectName(QStringLiteral("FirstRunShellSelector"));
    UiIcons::modernizePopup(m_shellSelector);
    terminalCard->addRow([this]() { return tr("Monospace font"); }, m_fontCombo);
    terminalCard->addRow([this]() { return tr("Font size"); }, m_fontSizeSpin);
    terminalCard->addRow([this]() { return tr("Default local terminal"); }, m_shellSelector);
    layout->addWidget(terminalCard);

    m_errorLabel = new QLabel(this);
    m_errorLabel->setObjectName(QStringLiteral("FirstRunSaveErrorLabel"));
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setVisible(false);
    layout->addWidget(m_errorLabel);

    layout->addStretch(1);

    auto *buttons = new QHBoxLayout();
    m_skipButton = new QPushButton(this);
    m_skipButton->setObjectName(QStringLiteral("FirstRunSkipButton"));
    m_continueButton = new QPushButton(this);
    m_continueButton->setObjectName(QStringLiteral("FirstRunContinueButton"));
    m_continueButton->setDefault(true);
    buttons->addWidget(m_skipButton);
    buttons->addStretch(1);
    buttons->addWidget(m_continueButton);
    layout->addLayout(buttons);

    i18n::onRetranslate(this, [this]() {
        setWindowTitle(tr("Welcome to Shellium"));
        m_titleLabel->setText(tr("Set up your workspace"));
        m_subtitleLabel->setText(
            tr("Choose language, appearance, and the local terminal you want to start by default. You can change these later in Settings."));
        m_skipButton->setText(tr("Skip for now"));
        m_continueButton->setText(tr("Continue"));
        if (!m_lastPersistError.isEmpty()) {
            m_errorLabel->setText(
                tr("Could not save your first-run settings: %1").arg(m_lastPersistError));
        }
        const int systemIndex = m_languageSelector->findData(QStringLiteral("system"));
        if (systemIndex >= 0) {
            m_languageSelector->setItemText(systemIndex,
                                            LocalizationService::availableLanguages().constFirst().nativeName);
        }
    });

    connect(m_languageSelector, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_populating) {
            return;
        }
        persistCurrentChoices();
    });
    connect(m_themeSelector, &SegmentedControl::currentDataChanged, this, [this](int) {
        if (m_populating) {
            return;
        }
        persistCurrentChoices();
    });
    connect(m_fontCombo, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_populating) {
            return;
        }
        persistCurrentChoices();
    });
    connect(m_fontSizeSpin, &QSpinBox::valueChanged, this, [this](int) {
        if (m_populating) {
            return;
        }
        persistCurrentChoices();
    });
    connect(m_shellSelector, &QComboBox::currentIndexChanged, this, [this](int) {
        if (m_populating) {
            return;
        }
        persistCurrentChoices();
    });
    connect(m_continueButton, &QPushButton::clicked, this, [this]() {
        // 写入失败时不能关闭对话框，否则用户以为配置已生效，下次启动却仍是旧值。
        if (persistCurrentChoices()) {
            accept();
        }
    });
    connect(m_skipButton, &QPushButton::clicked, this, [this]() { reject(); });

    populateFromSettings();
    startLocalShellDetection();
}

/**
 * @brief 拦截 Esc / 关闭，把当前选择尽量写入后再结束对话框。
 *
 * 无参数、无返回值。即使最后一次保存失败也关闭：MainWindow 仍会写完成标记，避免用户
 * 被困在向导里；失败原因会在关闭前写入可见标签，便于日志或测试观察到。
 */
void FirstRunConfigDialog::reject()
{
    // Esc 与窗口关闭都走 reject()。向导必须记为已跳过，否则下次启动会再次打断用户。
    persistCurrentChoices();
    QDialog::reject();
}

/**
 * @brief 用当前设置快照填充控件。
 *
 * 无参数、无返回值。填充期间设置 m_populating，防止 currentIndexChanged 把尚未展示完
 * 的中间值写回数据库。
 */
void FirstRunConfigDialog::populateFromSettings()
{
    m_populating = true;
    const TerminalSettings settings = m_settingsService->currentSettings();
    const int languageIndex = m_languageSelector->findData(settings.language);
    m_languageSelector->setCurrentIndex(languageIndex >= 0 ? languageIndex : 0);
    m_themeSelector->setCurrentData(static_cast<int>(settings.themeMode));
    const QString desiredFamily = settings.fontFamily.isEmpty()
        ? QFontDatabase::systemFont(QFontDatabase::FixedFont).family()
        : settings.fontFamily;
    const int fontIndex = m_fontCombo->findData(desiredFamily);
    m_fontCombo->setCurrentIndex(fontIndex >= 0 ? fontIndex : 0);
    m_fontSizeSpin->setValue(settings.fontPointSize);
    m_populating = false;
}

/**
 * @brief 把控件当前值写入设置服务。
 * @return 保存成功返回 true；失败时显示错误并返回 false。
 *
 * 必须在 GUI 线程调用：设置服务断言当前线程，且错误标签属于本对话框。
 */
bool FirstRunConfigDialog::persistCurrentChoices()
{
    TerminalSettings settings = m_settingsService->currentSettings();
    settings.language = m_languageSelector->currentData().toString();
    settings.themeMode = static_cast<ThemeMode>(m_themeSelector->currentData());
    settings.fontFamily = m_fontCombo->currentData().toString();
    settings.fontPointSize = m_fontSizeSpin->value();
    const QString shellId = m_shellSelector->currentData().toString();
    if (!shellId.isEmpty()) {
        settings.defaultLocalShellId = shellId;
    }

    QString error;
    if (!m_settingsService->save(settings, &error)) {
        showPersistError(error);
        return false;
    }
    showPersistError(QString());
    if (m_localization != nullptr) {
        m_localization->apply(m_localization->resolve(settings.language));
    }
    return true;
}

/**
 * @brief 显示或清除保存失败提示。
 * @param message 设置服务返回的原因；空串隐藏标签。
 *
 * 无返回值。文案走 tr()，语言热切换时用 m_lastPersistError 重译。
 */
void FirstRunConfigDialog::showPersistError(const QString &message)
{
    m_lastPersistError = message.trimmed();
    if (m_errorLabel == nullptr) {
        return;
    }
    if (m_lastPersistError.isEmpty()) {
        m_errorLabel->clear();
        m_errorLabel->setVisible(false);
        return;
    }
    m_errorLabel->setText(tr("Could not save your first-run settings: %1").arg(m_lastPersistError));
    m_errorLabel->setVisible(true);
}

/**
 * @brief 在后台探测本地终端并填充默认 Shell 下拉框。
 *
 * 无参数、无返回值。探测访问磁盘并可能等待 WSL，必须离开 GUI 线程。结果通过
 * QMetaObject::invokeMethod 回到应用对象；QPointer 只在 GUI 线程检查，避免工作线程
 * 读写窗口生命周期。
 */
void FirstRunConfigDialog::startLocalShellDetection()
{
    // 填充“正在检测”占位项会触发 currentIndexChanged。此时用户尚未改选择，不能把这次
    // 程序改写下库；数据库不可用时更不能在对话框刚创建就把错误标签亮出来。
    m_populating = true;
    m_shellSelector->clear();
    m_shellSelector->addItem(tr("Detecting local terminals…"), QString());
    m_shellSelector->setEnabled(false);
    m_populating = false;

    QPointer<FirstRunConfigDialog> guard(this);
    (void)QtConcurrent::run([guard]() {
        const QList<LocalShellProfile> profiles = LocalShellCatalog::detect();
        // 与欢迎页相同：工作线程不得触碰 QPointer 或下拉框，结果必须回到 GUI 线程再填充。
        QCoreApplication *application = QCoreApplication::instance();
        if (application == nullptr) {
            return;
        }
        QMetaObject::invokeMethod(
            application,
            [guard, profiles]() {
                if (!guard.isNull()) {
                    guard->applyDetectedShells(profiles);
                }
            },
            Qt::QueuedConnection);
    });
}

/**
 * @brief 用探测结果刷新默认 Shell 下拉框，尽量保持当前选择。
 * @param profiles 后台 detect() 的结果；可为空。
 *
 * 无返回值。必须在 GUI 线程调用。填充期间屏蔽保存，避免程序改下拉框触发写库。
 */
void FirstRunConfigDialog::applyDetectedShells(const QList<LocalShellProfile> &profiles)
{
    m_populating = true;
    m_shellSelector->clear();
    for (const LocalShellProfile &profile : profiles) {
        m_shellSelector->addItem(profile.displayName, profile.id);
    }
    const QString preferred = m_settingsService->currentSettings().defaultLocalShellId;
    const LocalShellProfile resolved = LocalShellCatalog::resolveDefault(profiles, preferred);
    const int index = m_shellSelector->findData(resolved.id);
    m_shellSelector->setCurrentIndex(index >= 0 ? index : 0);
    m_shellSelector->setEnabled(m_shellSelector->count() > 0);
    m_populating = false;
}
