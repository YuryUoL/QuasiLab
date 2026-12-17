#pragma once

#include <QDockWidget>
#include <QPoint>

class QTreeWidget;
class QTreeWidgetItem;

namespace QuasiLab::UI {

class ExplorerDock : public QDockWidget {
    Q_OBJECT

public:
    explicit ExplorerDock(QWidget* parent = nullptr);
    ~ExplorerDock() override = default;

    void addLoadedGraph(const QString& graphId, const QString& name, std::size_t vCount, std::size_t eCount);
    void removeLoadedGraph(const QString& graphId);

signals:
    void graphSelected(const QString& graphId);
    void graphDeleteRequested(const QString& graphId);

private slots:
    void onItemActivated(QTreeWidgetItem* item, int column);
    void onCustomContextMenuRequested(const QPoint& pos);

private:
    void setupTree();

    QTreeWidget* m_tree{nullptr};
    QTreeWidgetItem* m_loadedGraphsRoot{nullptr};
};

} // namespace QuasiLab::UI