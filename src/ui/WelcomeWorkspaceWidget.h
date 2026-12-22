#pragma once

#include "core/HostRecord.h"
#include "terminal/LocalShellProfile.h"

#include <QList>
#include <QWidget>

class ApplicationDatabase;
class QBoxLayout;
class QLabel;
class QPushButton;
class QResizeEvent;
class QScrollArea;
class QVBoxLayout;
class QHBoxLayout;

/**
 * @brief 没有任何会话标签时展示的欢迎页。
 *
 * 标题下方将启动操作与最近连接并排展示，窄屏时按阅读顺序切换为
 * 单列；键盘可在按钮间移动焦点。本地 Shell 探测放到后台，避免 `wsl.exe` 卡住首屏。
 */
class WelcomeWorkspaceWidget final : public QWidget {
    Q_OBJECT

public:
    /**
     * @brief 创建欢迎页。
     * @param database 已初始化数据库，用于读取最近连接；可为空，此时最近分区显示空态。
     * @param parent Qt 父控件。
     */
    explicit WelcomeWorkspaceWidget(ApplicationDatabase *database, QWidget *parent = nullptr);

    /**
     * @brief 按当前数据库与探测结果刷新两个分区。
     *
     * 主窗口在连接成功、主机增删和重新显示欢迎页时调用。本地 Shell 若尚未探测完成，
     * 只刷新最近连接，不打断后台任务。
     */
    void refresh();

    /** @brief 设置下次刷新使用的展示上限 limit，防止传入越界数量。 */
    void setRecentLimit(int limit) { m_recentLimit = qBound(1, limit, 50); }

    /**
     * @brief 设置当前默认本地终端 id，用于在对应链接上标出“Default”。
     * @param profileId 持久化的稳定 id；空表示尚未选择。
     */
    void setDefaultLocalShellId(const QString &profileId);

    /**
     * @brief 返回最近一次成功探测到的本地终端列表。
     * @return 档案副本；探测尚未完成时可能为空。
     */
    [[nodiscard]] QList<LocalShellProfile> detectedLocalShells() const;

    /**
     * @brief 从连接历史收集仍存在的保存主机，按最近成功时间去重。
     * @param database 已初始化数据库。
     * @param limit 最多返回的主机数量。
     * @param errorMessage 查询失败时接收原因；可为空。
     * @return 仍可连接的主机记录；失败或没有记录时返回空列表。
     *
     * 过滤规则：忽略失败记录、空 hostId、已删除主机和分组节点；同一主机只保留最近一条。
     * 移除仅影响欢迎页，后续成功连接自动重新列出。
     */
    [[nodiscard]] static QList<HostRecord> recentSavedHosts(ApplicationDatabase *database,
                                                            int limit,
                                                            QString *errorMessage = nullptr);

signals:
    /** @brief 用户选择一条最近主机，主窗口应走 connectSavedHost。 */
    void recentHostActivated(const QString &hostId);

    /** @brief 请求选择通往 hostId 的跳板，取消后保持当前欢迎页。 */
    void chainRequested(const QString &hostId);

    /** @brief 用户选择一条本地终端档案。 */
    void localShellActivated(const QString &profileId);

    /** @brief 用户把某条本地终端设为默认。 */
    void defaultLocalShellRequested(const QString &profileId);

    /** @brief 用户请求打开新建连接对话框。 */
    void newConnectionRequested();

protected:
    /** @brief 宽度变化时按窄屏阈值调整分区方向。 */
    void resizeEvent(QResizeEvent *event) override;

private:
    /** @brief 重建最近连接链接。 */
    void rebuildRecentHosts();

    /** @brief 用当前探测结果重建本地终端链接。 */
    void rebuildLocalShells();

    /** @brief 启动一次后台本地 Shell 探测。 */
    void startLocalShellDetection();

    /** 两个分区共享的布局，缩放时只改变排列方向，保留焦点和已有探测结果。 */
    QBoxLayout *m_sections = nullptr;

    ApplicationDatabase *m_database = nullptr;
    QLabel *m_titleLabel = nullptr;
    QLabel *m_hintLabel = nullptr;
    /** 设置服务注入之前采用默认十条。 */
    int m_recentLimit = 10;
    QLabel *m_recentTitle = nullptr;
    QLabel *m_recentEmpty = nullptr;
    QWidget *m_recentGrid = nullptr;
    QLabel *m_localTitle = nullptr;
    QLabel *m_localEmpty = nullptr;
    QWidget *m_localGrid = nullptr;
    QPushButton *m_newConnectionButton = nullptr;
    QScrollArea *m_scrollArea = nullptr;
    QList<LocalShellProfile> m_localShells;
    QString m_defaultLocalShellId;
    bool m_localShellsReady = false;
    int m_detectGeneration = 0;
};
