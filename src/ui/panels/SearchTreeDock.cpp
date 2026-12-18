#include "quasilab/ui/panels/SearchTreeDock.h"
#include "quasilab/search/SearchTree.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStringList>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

namespace QuasiLab::UI {

namespace {

QString nodeTitle(const Search::SearchNode& node)
{
    if (!node.individualizedVertex.has_value())
        return QStringLiteral("#%1 root").arg(node.id);
    return QStringLiteral("#%1 I(v%2)").arg(node.id).arg(*node.individualizedVertex);
}

QString nodeStatus(const Search::SearchNode& node)
{
    if (!node.children.empty())
        return QStringLiteral("expanded");
    if (Search::hasNonSingletonClass(node))
        return QStringLiteral("open");
    return QStringLiteral("discrete");
}

QString nodeClassesText(const Search::SearchNode& node)
{
    const std::size_t classes = Search::vertexClassCount(node);
    if (node.algorithm == Search::AlgorithmKind::WL2)
        return QStringLiteral("%1 (%2 rel)").arg(classes).arg(node.numPairClasses);
    return QString::number(classes);
}

QString nodeTooltip(const Search::SearchNode& node)
{
    if (node.individualizedVertex.has_value()) {
        return QCoreApplication::translate("SearchTreeDock",
                                           "Depth %1, individualized vertex %2")
            .arg(node.depth)
            .arg(*node.individualizedVertex);
    }
    return QCoreApplication::translate("SearchTreeDock",
                                       "Root node (WL refinement of the base graph)");
}

QString individualizationTrace(const Search::SearchTree& tree, int nodeId)
{
    QStringList steps;
    steps << QStringLiteral("root");
    for (int pathNodeId : tree.pathToNode(nodeId)) {
        const Search::SearchNode* node = tree.node(pathNodeId);
        if (node != nullptr && node->individualizedVertex.has_value())
            steps << QStringLiteral("v%1").arg(*node->individualizedVertex);
    }
    return steps.join(QStringLiteral(" -> "));
}

} // namespace

SearchTreeDock::SearchTreeDock(QWidget* parent)
    : QDockWidget(tr("Search Tree"), parent)
{
    setObjectName("SearchTreeDock");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);
    setupUi();
    clear();
}

void SearchTreeDock::setupUi()
{
    auto* container = new QWidget(this);
    auto* layout = new QVBoxLayout(container);
    layout->setContentsMargins(4, 4, 4, 4);
    layout->setSpacing(4);

    m_summary = new QLabel(tr("No active search tree."), container);
    m_summary->setWordWrap(true);
    m_summary->setTextFormat(Qt::RichText);

    m_tree = new QTreeWidget(container);
    m_tree->setObjectName("SearchTreeWidget");
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels({tr("Node"), tr("Depth"), tr("Classes"), tr("Status")});
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_tree->setAlternatingRowColors(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setToolTip(tr("Click a node to display its graph and partition in the canvas."));

    auto handleActivation = [this](QTreeWidgetItem* item, int /*column*/)
    {
        if (!item)
            return;
        bool ok = false;
        const int nodeId = item->data(0, Qt::UserRole).toInt(&ok);
        if (ok)
            emit nodeSelected(nodeId);
    };
    connect(m_tree, &QTreeWidget::itemClicked, this, handleActivation);
    connect(m_tree, &QTreeWidget::itemActivated, this, handleActivation);

    auto* controls = new QHBoxLayout();
    controls->setSpacing(4);

    m_btnReset = new QPushButton(tr("Reset Tree"), container);
    m_btnReset->setToolTip(tr("Rebuild the search tree root from the active graph and algorithm."));
    m_btnExpand = new QPushButton(tr("Expand Cell"), container);
    m_btnExpand->setToolTip(tr("Create one child for each vertex in the smallest non-singleton class."));
    m_btnIndividualize = new QPushButton(tr("Individualize"), container);
    m_btnIndividualize->setToolTip(tr("Individualize the selected vertex in the current node and refine."));

    m_vertexSpin = new QSpinBox(container);
    m_vertexSpin->setObjectName("SearchTreeVertexSpin");
    m_vertexSpin->setMinimum(0);
    m_vertexSpin->setMaximum(0);
    m_vertexSpin->setToolTip(tr("Vertex to individualize from the currently selected node."));

    controls->addWidget(m_btnReset);
    controls->addWidget(m_btnExpand);
    controls->addSpacing(8);
    controls->addWidget(new QLabel(tr("Vertex:"), container));
    controls->addWidget(m_vertexSpin);
    controls->addWidget(m_btnIndividualize);
    controls->addStretch(1);

    connect(m_btnReset, &QPushButton::clicked, this, &SearchTreeDock::resetRequested);
    connect(m_btnExpand, &QPushButton::clicked, this, [this]()
    {
        if (m_currentNodeId >= 0)
            emit expandRequested(m_currentNodeId);
    });
    connect(m_btnIndividualize, &QPushButton::clicked, this, [this]()
    {
        if (m_currentNodeId >= 0) {
            emit individualizeRequested(
                m_currentNodeId,
                static_cast<Graph::VertexId>(m_vertexSpin->value()));
        }
    });

    m_trace = new QLabel(tr("Trace: none"), container);
    m_trace->setObjectName("SearchTreeTrace");
    m_trace->setWordWrap(true);
    m_trace->setTextFormat(Qt::RichText);
    m_trace->setToolTip(tr("Order in which vertices were individualized along the current branch."));

    layout->addWidget(m_summary);
    layout->addWidget(m_tree, 1);
    layout->addWidget(m_trace);
    layout->addLayout(controls);

    setWidget(container);
}

void SearchTreeDock::clear()
{
    QSignalBlocker blocker(m_tree);
    m_tree->clear();
    m_currentNodeId = -1;
    m_summary->setText(tr("No active search tree."));
    m_trace->setText(tr("Trace: none"));
    m_vertexSpin->setMaximum(0);
    m_btnReset->setEnabled(false);
    m_btnExpand->setEnabled(false);
    m_btnIndividualize->setEnabled(false);
}

QTreeWidgetItem* SearchTreeDock::addNode(const Search::SearchTree& tree,
                                         int nodeId,
                                         QTreeWidgetItem* parentItem,
                                         int currentNodeId,
                                         QTreeWidgetItem** currentItem)
{
    const Search::SearchNode* node = tree.node(nodeId);
    if (!node)
        return nullptr;

    const QStringList columns = {
        nodeTitle(*node),
        QString::number(node->depth),
        nodeClassesText(*node),
        nodeStatus(*node)
    };

    QTreeWidgetItem* item = parentItem
        ? new QTreeWidgetItem(parentItem, columns)
        : new QTreeWidgetItem(m_tree, columns);
    item->setData(0, Qt::UserRole, node->id);
    const QString tip = nodeTooltip(*node);
    for (int column = 0; column < item->columnCount(); ++column)
        item->setToolTip(column, tip);
    if (node->id == currentNodeId) {
        QFont font = item->font(0);
        font.setBold(true);
        item->setFont(0, font);
        if (currentItem != nullptr)
            *currentItem = item;
    }

    for (int childId : node->children)
        addNode(tree, childId, item, currentNodeId, currentItem);

    return item;
}

void SearchTreeDock::rebuild(const Search::SearchTree& tree, int currentNodeId)
{
    if (tree.empty()) {
        clear();
        return;
    }

    QSignalBlocker blocker(m_tree);
    m_tree->clear();
    m_currentNodeId = currentNodeId;

    QTreeWidgetItem* currentItem = nullptr;
    addNode(tree, tree.rootId(), nullptr, currentNodeId, &currentItem);

    m_tree->expandAll();
    if (currentItem != nullptr) {
        m_tree->setCurrentItem(currentItem);
        m_tree->scrollToItem(currentItem);
    }

    const Search::SearchNode* current = tree.node(currentNodeId);
    const Search::SearchNode* root = tree.node(tree.rootId());
    if (current != nullptr && root != nullptr) {
        m_summary->setText(tr("<b>Current:</b> #%1 %2 &nbsp;|&nbsp; %3 &nbsp;|&nbsp; depth %4 &nbsp;|&nbsp; classes %5 &nbsp;|&nbsp; nodes %6")
                               .arg(current->id)
                               .arg(nodeTitle(*current).section(' ', 1))
                               .arg(QString::fromLatin1(Search::algorithmName(current->algorithm)))
                               .arg(current->depth)
                               .arg(nodeClassesText(*current))
                               .arg(tree.nodes().size()));
        m_trace->setText(tr("<b>Trace:</b> %1").arg(individualizationTrace(tree, current->id)));

        const std::size_t n = root->graph.numVertices();
        const int maxVertex = n > 0 ? static_cast<int>(n - 1) : 0;
        m_vertexSpin->setMaximum(maxVertex);
        if (m_vertexSpin->value() > maxVertex)
            m_vertexSpin->setValue(maxVertex);
    } else {
        m_trace->setText(tr("Trace: none"));
    }

    m_btnReset->setEnabled(true);
    m_btnExpand->setEnabled(current != nullptr && current->children.empty() &&
                            Search::hasNonSingletonClass(*current));
    m_btnIndividualize->setEnabled(current != nullptr &&
                                   Search::hasNonSingletonClass(*current));
}

} // namespace QuasiLab::UI
