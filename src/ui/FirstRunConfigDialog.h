#pragma once

#include "settings/TerminalSettings.h"
#include "terminal/LocalShellProfile.h"

#include <QDialog>
#include <QList>

class QComboBox;
class QLabel;
class QPushButton;
class QSpinBox;
class SegmentedControl;
class TerminalSettingsService;
class LocalizationService;

/**
 * @brief 首次安装启动时的自定义配置对话框。
 *
 * 复用设置服务即时写入语言、主题、字体字号和默认本地 Shell。Continue 与 Skip 都会把
 * 向导标为完成；Esc 关闭同样视为跳过，避免每次启动重复弹出。语言切换走
 * LocalizationService，对话框自身按 i18n::onRetranslate 热切换文案。
 */
class FirstRunConfigDialog final : public QDialog {
    Q_OBJECT

public:
    /**
     * @brief 创建首次配置对话框。
     * @param settingsService 应用级设置服务，不可为空，生命周期覆盖本对话框。
     * @param localization 语言服务；可为空，此时只保存语言偏好而不立即装载翻译器。
     * @param parent Qt 父窗口。
     */
    explicit FirstRunConfigDialog(TerminalSettingsService *settingsService,
                                  LocalizationService *localization,
                                  QWidget *parent = nullptr);

protected:
    /**
     * @brief 拦截 Esc / 关闭，把向导标为已跳过。
     * @param event 关闭事件。
     */
    void reject() override;

private:
    /** @brief 用当前设置快照填充控件。 */
    void populateFromSettings();

    /**
     * @brief 把控件值写入设置服务。
     * @return 写入成功返回 true；失败时在对话框内显示原因并返回 false。
     */
    bool persistCurrentChoices();

    /**
     * @brief 在对话框内显示或清除保存失败原因。
     * @param message 失败原因；空串表示隐藏提示。
     *
     * 保存失败必须让用户看见，否则 Continue 看起来毫无反应，用户会以为配置已经生效。
     */
    void showPersistError(const QString &message);

    /** @brief 后台探测本地终端并填充默认 Shell 下拉框。 */
    void startLocalShellDetection();

    /** @brief 用探测结果刷新默认 Shell 下拉框，尽量保持当前选择。 */
    void applyDetectedShells(const QList<LocalShellProfile> &profiles);

    TerminalSettingsService *m_settingsService = nullptr;
    LocalizationService *m_localization = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_subtitleLabel = nullptr;
    QComboBox *m_languageSelector = nullptr;
    SegmentedControl *m_themeSelector = nullptr;
    QComboBox *m_fontCombo = nullptr;
    QSpinBox *m_fontSizeSpin = nullptr;
    QComboBox *m_shellSelector = nullptr;
    QPushButton *m_continueButton = nullptr;
    QPushButton *m_skipButton = nullptr;
    /** @brief 保存失败时展示原因；成功写入后隐藏。 */
    QLabel *m_errorLabel = nullptr;
    /** @brief 最近一次保存失败的原文，供语言热切换时重新拼出可见提示。 */
    QString m_lastPersistError;
    bool m_populating = false;
};
