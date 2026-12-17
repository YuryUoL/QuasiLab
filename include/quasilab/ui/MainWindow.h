#pragma once

#include "quasilab/graph/Graph.h"
#include "quasilab/execution/AlgorithmRunner.h"
#include "quasilab/execution/CommandDispatcher.h"
#include "quasilab/groups/PermutationGroup.h"

#include <optional>
#include <QMainWindow>
#include <string>
#include <unordered_map>
#include <memory>


class QComboBox;

namespace QuasiLab::UI {

enum class AlgorithmType {
    WL_1D,
    WL_2D
};

class GraphCanvas;
class ExplorerDock;
class InspectorDock;
class PartitionDock;
class ConsoleDock;
class DebuggerDock;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void onVertexSelected(Graph::VertexId v);
    void onSelectionCleared();
    void onExplorerGraphSelected(const QString& key);
    void onGraphDeleteRequested(const QString& key);
    void onDeleteActiveGraph();
    void onConsoleCommand(const QString& cmd);

    // Algorithm selection slot
    void onAlgorithmTypeChanged(int index);

    void onAlgorithmRun();
    void onAlgorithmStep();
    void onAlgorithmPause();
    void onAlgorithmReset();

private:
    void setupUi();
    void setupCommands();
    void createMenus();
    void createToolBars();
    void createStatusBar();

    void setActiveGraph(const std::string& id, const std::string& name, Graph::Graph g);
    void setupAlgorithmForActiveGraph();
    void deleteGraph(const std::string& id);
    void updatePartitionDisplay();

    std::optional<QuasiLab::Groups::PermutationGroup> m_activeGroup;
    GraphCanvas*   m_canvas{nullptr};
    ExplorerDock*  m_explorerDock{nullptr};
    InspectorDock* m_inspectorDock{nullptr};
    PartitionDock* m_partitionDock{nullptr};
    ConsoleDock*   m_consoleDock{nullptr};
    DebuggerDock*  m_debuggerDock{nullptr};

    QComboBox*     m_comboAlgorithmSelector{nullptr};
    QAction*       m_actReset{nullptr};

    std::unordered_map<std::string, Graph::Graph> m_graphStore;
    std::string m_activeGraphId;

    AlgorithmType m_currentAlgoType{AlgorithmType::WL_1D};
    Execution::AlgorithmRunner m_runner;
    Execution::CommandDispatcher m_dispatcher;
};

} // namespace QuasiLab::UI