#pragma once

#include "quasilab/graph/Graph.h"

#include <QGraphicsView>
#include <vector>
#include <optional>

class QGraphicsScene;
class QWheelEvent;
class QKeyEvent;
class QMouseEvent;

namespace QuasiLab::UI {

class VertexItem;
class EdgeItem;

class GraphCanvas : public QGraphicsView {
    Q_OBJECT

public:
    explicit GraphCanvas(QWidget* parent = nullptr);
    ~GraphCanvas() override = default;

    void renderGraph(const Graph::Graph& graph);
    void updateColors(const std::vector<Graph::ColorId>& colors);
    void updateEdgeColors(const std::vector<Graph::ColorId>& edgeColors);
    void resetEdgeColors();
    void clearCanvas();
    void fitGraphInView();

    void zoomIn();
    void zoomOut();
    void resetZoom();

signals:
    void vertexSelected(Graph::VertexId v);
    void selectionCleared();

protected:
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private slots:
    void onSceneSelectionChanged();

private:
    void applyZoom(double factor);

    QGraphicsScene* m_scene{nullptr};
    std::vector<VertexItem*> m_vertexItems;
    std::vector<EdgeItem*>   m_edgeItems; // Exactly mirrors graph.edges() order
    double m_currentZoom{1.0};
};

} // namespace QuasiLab::UI