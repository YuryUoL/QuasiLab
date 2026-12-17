#include "quasilab/ui/panels/PartitionDock.h"

#include <QTreeWidget>
#include <QHeaderView>
#include <QPainter>
#include <QPixmap>
#include <algorithm>
#include <sstream>
#include <format>

namespace QuasiLab::UI {

static const std::vector<QColor> SwatchPalette = {
    QColor(70, 130, 180),  // SteelBlue
    QColor(220, 80, 80),   // Crimson
    QColor(60, 179, 113),  // MediumSeaGreen
    QColor(238, 153, 34),  // DarkOrange
    QColor(147, 112, 219), // MediumPurple
    QColor(218, 112, 214), // Orchid
    QColor(72, 209, 204),  // Turquoise
    QColor(188, 143, 143)  // RosyBrown
};

static QIcon createColorSwatch(Graph::ColorId colorId)
{
    QPixmap pix(14, 14);
    QColor col = SwatchPalette[colorId % SwatchPalette.size()];
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(col.darker(150), 1.5));
    p.setBrush(col);
    p.drawRoundedRect(1, 1, 12, 12, 3, 3);
    return QIcon(pix);
}

PartitionDock::PartitionDock(QWidget* parent)
    : QDockWidget(tr("Partition / Equivalence Classes"), parent)
{
    setObjectName("PartitionDock");
    setAllowedAreas(Qt::RightDockWidgetArea | Qt::LeftDockWidgetArea | Qt::BottomDockWidgetArea);
    setupTree();
}

void PartitionDock::setupTree()
{
    m_tree = new QTreeWidget(this);
    m_tree->setObjectName("PartitionTree");
    m_tree->setHeaderLabels({tr("Class"), tr("Size"), tr("Members / Invariant")});
    m_tree->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tree->header()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_tree->setAlternatingRowColors(true);
    m_tree->setRootIsDecorated(true);

    setWidget(m_tree);
}

void PartitionDock::clear()
{
    m_tree->clear();
}

void PartitionDock::displayVertexPartition(const std::vector<Graph::ColorId>& colors)
{
    m_tree->clear();
    if (colors.empty()) return;

    std::map<Graph::ColorId, std::vector<Graph::VertexId>> classes;
    for (std::size_t i = 0; i < colors.size(); ++i) {
        classes[colors[i]].push_back(static_cast<Graph::VertexId>(i));
    }

    auto* root = new QTreeWidgetItem(m_tree, {
        tr("Vertex Partition (1-WL)"),
        QString::number(colors.size()),
        tr("%1 distinct classes").arg(classes.size())
    });

    for (const auto& [colorId, members] : classes) {
        std::ostringstream oss;
        oss << "{";
        for (std::size_t k = 0; k < members.size(); ++k) {
            oss << members[k];
            if (k + 1 < members.size()) oss << ", ";
            if (k > 25) {
                oss << "... +" << (members.size() - 25) << " more";
                break;
            }
        }
        oss << "}";

        auto* item = new QTreeWidgetItem(root, {
            tr("Class %1").arg(colorId),
            QString::number(members.size()),
            QString::fromStdString(oss.str())
        });
        item->setIcon(0, createColorSwatch(colorId));
    }

    root->setExpanded(true);
}

void PartitionDock::displayTwoWLPartition(const std::vector<Graph::ColorId>& diagColors,
                                         const std::vector<Graph::Edge>& edges,
                                         const std::vector<Graph::ColorId>& edgeColors,
                                         std::size_t totalRelations)
{
    m_tree->clear();

    // 1. Diagonal Vertex Classes
    std::map<Graph::ColorId, std::vector<Graph::VertexId>> vertClasses;
    for (std::size_t i = 0; i < diagColors.size(); ++i) {
        vertClasses[diagColors[i]].push_back(static_cast<Graph::VertexId>(i));
    }

    auto* vertRoot = new QTreeWidgetItem(m_tree, {
        tr("Diagonal Vertex Orbits"),
        QString::number(diagColors.size()),
        tr("%1 classes").arg(vertClasses.size())
    });

    for (const auto& [colorId, members] : vertClasses) {
        std::ostringstream oss;
        oss << "{";
        for (std::size_t k = 0; k < members.size(); ++k) {
            oss << members[k];
            if (k + 1 < members.size()) oss << ", ";
        }
        oss << "}";

        auto* item = new QTreeWidgetItem(vertRoot, {
            tr("Vertex Class %1").arg(colorId),
            QString::number(members.size()),
            QString::fromStdString(oss.str())
        });
        item->setIcon(0, createColorSwatch(colorId));
    }

    // 2. Undirected Edge Relations (Symmetric Classes)
    std::map<Graph::ColorId, std::vector<std::string>> edgeClasses;
    for (std::size_t i = 0; i < edges.size() && i < edgeColors.size(); ++i) {
        std::string eStr = std::format("({},{})", edges[i].u, edges[i].v);
        edgeClasses[edgeColors[i]].push_back(std::move(eStr));
    }

    auto* edgeRoot = new QTreeWidgetItem(m_tree, {
        tr("Edge Relations (2-WL)"),
        QString::number(edges.size()),
        tr("%1 edge classes | Total CC Relations: %2").arg(edgeClasses.size()).arg(totalRelations)
    });

    for (const auto& [relId, memberEdges] : edgeClasses) {
        std::ostringstream oss;
        oss << "{";
        for (std::size_t k = 0; k < memberEdges.size(); ++k) {
            oss << memberEdges[k];
            if (k + 1 < memberEdges.size()) oss << ", ";
            if (k > 20) {
                oss << "... +" << (memberEdges.size() - 20) << " more";
                break;
            }
        }
        oss << "}";

        auto* item = new QTreeWidgetItem(edgeRoot, {
            tr("Relation R_%1").arg(relId),
            QString::number(memberEdges.size()),
            QString::fromStdString(oss.str())
        });
        item->setIcon(0, createColorSwatch(relId));
    }

    vertRoot->setExpanded(true);
    edgeRoot->setExpanded(true);
}

} // namespace QuasiLab::UI