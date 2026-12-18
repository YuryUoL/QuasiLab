#pragma once

#include "quasilab/graph/Graph.h"

#include <QDockWidget>

class QLabel;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class QTreeWidgetItem;

namespace QuasiLab::Search {
class SearchTree;
}

namespace QuasiLab::UI {

class SearchTreeDock : public QDockWidget {
    Q_OBJECT

public:
    explicit SearchTreeDock(QWidget* parent = nullptr);
    ~SearchTreeDock() override = default;

    void rebuild(const Search::SearchTree& tree, int currentNodeId);
    void clear();

signals:
    void nodeSelected(int nodeId);
    void resetRequested();
    void expandRequested(int nodeId);
    void individualizeRequested(int nodeId, Graph::VertexId vertex);

private:
    void setupUi();
    QTreeWidgetItem* addNode(const Search::SearchTree& tree,
                             int nodeId,
                             QTreeWidgetItem* parentItem,
                             int currentNodeId,
                             QTreeWidgetItem** currentItem);

    QTreeWidget* m_tree{nullptr};
    QLabel* m_summary{nullptr};
    QLabel* m_trace{nullptr};
    QSpinBox* m_vertexSpin{nullptr};
    QPushButton* m_btnReset{nullptr};
    QPushButton* m_btnExpand{nullptr};
    QPushButton* m_btnIndividualize{nullptr};
    int m_currentNodeId{-1};
};

} // namespace QuasiLab::UI
