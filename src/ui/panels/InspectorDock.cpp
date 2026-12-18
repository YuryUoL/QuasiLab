#include "quasilab/ui/panels/InspectorDock.h"

#include <QTableWidget>
#include <QHeaderView>

namespace QuasiLab::UI {

InspectorDock::InspectorDock(QWidget* parent)
    : QDockWidget(tr("Inspector"), parent)
{
    setObjectName("InspectorDock");
    setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    setupTable();
    clear();
}

void InspectorDock::setupTable()
{
    m_table = new QTableWidget(this);
    m_table->setObjectName("InspectorTable");
    m_table->setColumnCount(2);
    m_table->setHorizontalHeaderLabels({tr("Property"), tr("Value")});
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);

    setWidget(m_table);
}

void InspectorDock::addRow(const QString& key, const QString& val)
{
    int r = m_table->rowCount();
    m_table->insertRow(r);
    auto* kItem = new QTableWidgetItem(key);
    auto* vItem = new QTableWidgetItem(val);
    kItem->setToolTip(key);
    vItem->setToolTip(val);
    m_table->setItem(r, 0, kItem);
    m_table->setItem(r, 1, vItem);
}

void InspectorDock::inspectVertex(Graph::VertexId v, const Graph::Graph& graph,
                                  std::optional<Graph::ColorId> displayedClass)
{
    m_table->setRowCount(0);

    if (v >= graph.numVertices()) {
        clear();
        return;
    }

    addRow(tr("Selected Entity"), tr("Vertex"));
    addRow(tr("Vertex ID"), QString::number(v));
    addRow(tr("Degree"), QString::number(graph.degree(v)));

    QStringList nbrs;
    for (Graph::VertexId nbr : graph.neighbors(v)) {
        nbrs << QString::number(nbr);
    }
    addRow(tr("Neighbours"), QString("{%1}").arg(nbrs.join(", ")));
    addRow(tr("Colour Class"), QString::number(displayedClass.value_or(graph.color(v))));
    addRow(tr("Graph |V|"), QString::number(graph.numVertices()));
    addRow(tr("Graph |E|"), QString::number(graph.numEdges()));
    addRow(tr("Is Regular?"), graph.isRegular() ? tr("Yes (d=%1)").arg(graph.regularDegree().value_or(0)) : tr("No"));
    addRow(tr("Is Connected?"), graph.isConnected() ? tr("Yes") : tr("No"));
}

void InspectorDock::clear()
{
    m_table->setRowCount(0);
    addRow(tr("Selected Entity"), tr("None"));
    addRow(tr("Hint"), tr("Select a vertex on the canvas to inspect"));
}

} // namespace QuasiLab::UI