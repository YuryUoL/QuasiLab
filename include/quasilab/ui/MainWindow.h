#pragma once

#include "quasilab/graph/Graph.h"
#include "quasilab/execution/AlgorithmRunner.h"
#include "quasilab/execution/CommandDispatcher.h"
#include "quasilab/groups/GroupSession.h"
#include "quasilab/search/SearchTree.h"

#include <QMainWindow>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>

class QComboBox;
class QLabel;
class QSplitter;

namespace QuasiLab::UI
{

    enum class AlgorithmType
    {
        WL_1D,
        WL_2D
    };

    enum class WorkspaceMode
    {
        GraphAlgorithms,
        AlgebraLaboratory
    };

    class GraphCanvas;
    class AlgebraPanel;
    class ExplorerDock;
    class InspectorDock;
    class PartitionDock;
    class ConsoleDock;
    class DebuggerDock;
    class SearchTreeDock;

    namespace Commands
    {
        class GraphCommands;
        class AlgorithmCommands;
        class GroupCommands;
        class UiCommands;
        class TreeCommands;
    }

    class MainWindow : public QMainWindow
    {
        Q_OBJECT

    public:
        explicit MainWindow(QWidget *parent = nullptr);
        ~MainWindow() override;

    private slots:
        void onVertexSelected(Graph::VertexId v);
        void onSelectionCleared();
        void onExplorerGraphSelected(const QString &key);
        void onGraphDeleteRequested(const QString &key);
        void onDeleteActiveGraph();
        void onConsoleCommand(const QString &cmd);

        // Algorithm selection slot
        void onAlgorithmTypeChanged(int index);

        void onAlgorithmRun();
        void onAlgorithmStep();
        void onAlgorithmPause();
        void onAlgorithmReset();

        void onSearchNodeSelected(int nodeId);
        void onSearchTreeResetRequested();
        void onSearchTreeExpandRequested(int nodeId);
        void onSearchTreeIndividualizeRequested(int nodeId, Graph::VertexId vertex);

        void onWorkspaceModeChanged(int index);
        void onAlgebraHighlightChanged();
        void onAlgebraMessage(const QString &message);

    private:
        void setupUi();
        void setupCommands();
        void createMenus();
        void createToolBars();
        void createStatusBar();

        void resetSearchTree(bool viewRoot = false);
        bool viewSearchNode(int nodeId);
        void refreshSearchTreeDock();
        void deactivateSearchTreeView();
        void initializeTreeWorkingRefinement();
        [[nodiscard]] std::vector<Graph::VertexId> currentIndividualizedVertices(int nodeId) const;
        [[nodiscard]] const Graph::Graph *displayedGraph() const;

        void setActiveGraph(const std::string &id, const std::string &name, Graph::Graph g);
        void setupAlgorithmForActiveGraph();
        void deleteGraph(const std::string &id);
        void updatePartitionDisplay();
        void syncGroupSessionGraph(bool forceNewRevision = false);
        void applyAlgebraOverlay();
        void applyWorkspaceModeLayout();
        void applyAlgebraWorkspaceSizing();

        GraphCanvas *m_canvas{nullptr};
        QSplitter *m_workspaceSplitter{nullptr};
        AlgebraPanel *m_algebraPanel{nullptr};
        ExplorerDock *m_explorerDock{nullptr};
        InspectorDock *m_inspectorDock{nullptr};
        PartitionDock *m_partitionDock{nullptr};
        ConsoleDock *m_consoleDock{nullptr};
        DebuggerDock *m_debuggerDock{nullptr};
        SearchTreeDock *m_searchTreeDock{nullptr};

        QComboBox *m_comboAlgorithmSelector{nullptr};
        QComboBox *m_comboWorkspaceMode{nullptr};
        QLabel *m_labelAlgorithm{nullptr};
        QAction *m_actReset{nullptr};
        std::vector<QAction *> m_algorithmToolbarActions;
        int m_lastAlgebraPanelWidth{0};

        std::unordered_map<std::string, Graph::Graph> m_graphStore;
        std::unordered_map<std::string, std::string> m_graphNames;
        std::string m_activeGraphId;
        std::string m_activeGraphName;

        // Shared Algebra Laboratory state and graph-specific verification
        // revision tracking. The revision changes whenever active graph data
        // (vertices, edges, or vertex colors) changes, invalidating old graph
        // verification claims.
        Groups::GroupSession m_groupSession;
        std::string m_syncedGraphId;
        std::uint64_t m_graphRevisionCounter{0};
        std::uint64_t m_activeGraphRevision{0};
        std::vector<Graph::ColorId> m_syncedColors;
        std::size_t m_syncedNumVertices{0};
        std::size_t m_syncedNumEdges{0};
        WorkspaceMode m_workspaceMode{WorkspaceMode::GraphAlgorithms};

        AlgorithmType m_currentAlgoType{AlgorithmType::WL_1D};
        Execution::AlgorithmRunner m_runner;
        Execution::AlgorithmRunner m_treeRunner;
        Execution::CommandDispatcher m_dispatcher;
        Search::SearchTree m_searchTree;
        std::optional<int> m_viewingTreeNode;
        Graph::Graph m_treeWorkingGraph;
        bool m_treeWorkingActive{false};
        int m_treeWorkingNodeId{-1};

        std::unique_ptr<Commands::GraphCommands> m_graphCommands;
        std::unique_ptr<Commands::AlgorithmCommands> m_algorithmCommands;
        std::unique_ptr<Commands::GroupCommands> m_groupCommands;
        std::unique_ptr<Commands::UiCommands> m_uiCommands;
        std::unique_ptr<Commands::TreeCommands> m_treeCommands;

        void onVariableVertexSizeToggled(bool checked);
        void syncVariableVertexSizeUi(bool checked);

        QAction *m_actVarVertexSize = nullptr;
    };

} // namespace QuasiLab::UI