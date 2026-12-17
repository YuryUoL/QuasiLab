#include "quasilab/ui/panels/ExplorerDock.h"

#include <QTreeWidget>
#include <QHeaderView>
#include <QMenu>

namespace QuasiLab::UI {

ExplorerDock::ExplorerDock(QWidget* parent)
    : QDockWidget(tr("Graph Explorer"), parent)
{
    setObjectName("GraphExplorerDock");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setupTree();
}

void ExplorerDock::setupTree()
{
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("GraphExplorerTree");
    m_tree->setHeaderLabels({tr("Items"), tr("Size")});
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);

    // Enable context menu
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tree, &QTreeWidget::customContextMenuRequested,
            this, &ExplorerDock::onCustomContextMenuRequested);

    m_loadedGraphsRoot     = new QTreeWidgetItem(m_tree, {tr("Loaded Graphs"), tr("")});
    auto* standardFamilies = new QTreeWidgetItem(m_tree, {tr("Standard Families"), tr("")});
    auto* algebraicRoot    = new QTreeWidgetItem(m_tree, {tr("Algebraic / Babai Benchmarks"), tr("")});

    auto* petersen = new QTreeWidgetItem(standardFamilies, {tr("Petersen Graph"), tr("n=10, d=3")});
    petersen->setData(0, Qt::UserRole, QString("gen:petersen"));

    auto* j52 = new QTreeWidgetItem(algebraicRoot, {tr("Johnson J(5, 2)"), tr("n=10, d=6")});
    j52->setData(0, Qt::UserRole, QString("gen:j_5_2"));

    auto* j63 = new QTreeWidgetItem(algebraicRoot, {tr("Johnson J(6, 3)"), tr("n=20, d=9")});
    j63->setData(0, Qt::UserRole, QString("gen:j_6_3"));

    m_loadedGraphsRoot->setExpanded(true);
    standardFamilies->setExpanded(true);
    algebraicRoot->setExpanded(true);

    connect(m_tree, &QTreeWidget::itemActivated, this, &ExplorerDock::onItemActivated);
    connect(m_tree, &QTreeWidget::itemClicked, this, &ExplorerDock::onItemActivated);

    setWidget(m_tree);
}

void ExplorerDock::addLoadedGraph(const QString& graphId, const QString& name, std::size_t vCount, std::size_t eCount)
{
    for (int i = 0; i < m_loadedGraphsRoot->childCount(); ++i) {
        if (m_loadedGraphsRoot->child(i)->data(0, Qt::UserRole).toString() == graphId) {
            m_tree->setCurrentItem(m_loadedGraphsRoot->child(i));
            return;
        }
    }

    auto* item = new QTreeWidgetItem(m_loadedGraphsRoot, {
        name,
        QString("|V|=%1, |E|=%2").arg(vCount).arg(eCount)
    });
    item->setData(0, Qt::UserRole, graphId);
    m_tree->setCurrentItem(item);
}

void ExplorerDock::removeLoadedGraph(const QString& graphId)
{
    for (int i = 0; i < m_loadedGraphsRoot->childCount(); ++i) {
        auto* child = m_loadedGraphsRoot->child(i);
        if (child->data(0, Qt::UserRole).toString() == graphId) {
            delete child;
            return;
        }
    }
}

void ExplorerDock::onItemActivated(QTreeWidgetItem* item, int /*column*/)
{
    if (!item) return;
    QString key = item->data(0, Qt::UserRole).toString();
    if (!key.isEmpty()) {
        emit graphSelected(key);
    }
}

void ExplorerDock::onCustomContextMenuRequested(const QPoint& pos)
{
    QTreeWidgetItem* item = m_tree->itemAt(pos);
    if (!item || !item->parent()) return;

    // Only allow deletion of items under "Loaded Graphs"
    if (item->parent() == m_loadedGraphsRoot) {
        QString graphId = item->data(0, Qt::UserRole).toString();
        QMenu menu(this);
        QAction* actDelete = menu.addAction(tr("Delete Graph '%1'").arg(item->text(0)));
        connect(actDelete, &QAction::triggered, this, [this, graphId]() {
            emit graphDeleteRequested(graphId);
        });
        menu.exec(m_tree->viewport()->mapToGlobal(pos));
    }
}

} // namespace QuasiLab::UI