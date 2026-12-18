#pragma once

#include "quasilab/groups/GroupSession.h"
#include "quasilab/ui/canvas/GraphCanvas.h"

#include <QWidget>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;

namespace QuasiLab::UI
{

/**
 * @brief Interactive Algebra View sharing GroupSession and graph selection.
 *
 * The panel is never modal and never enumerates the group. It exposes group
 * construction, generator provenance/action, Permutalib orbits, point
 * stabilizers, a user-selected manual stabilizer chain and Permutalib's
 * automatic BSGS data.
 */
class AlgebraPanel : public QWidget
{
    Q_OBJECT

public:
    explicit AlgebraPanel(Groups::GroupSession* session, QWidget* parent = nullptr);
    ~AlgebraPanel() override = default;

    // Rebuilds all views from the shared session while preserving valid
    // selections.
    void refreshFromSession();

    // Shared Graph -> Algebra point selection.
    void selectPointFromGraph(Groups::Point point);
    void clearPointSelection();

    // Current visual overlay requested for the graph canvas.
    [[nodiscard]] GraphAlgebraOverlay currentOverlay() const;

signals:
    void highlightChanged();
    void messageEmitted(const QString& message);

private:
    void setupUi();
    void setupConstructionSection(QWidget* parent);
    void setupOverviewSection(QWidget* parent);
    void setupGeneratorsTab();
    void setupOrbitsTab();
    void setupStabilizerTab();
    void setupBsgsTab();

    void refreshHeader();
    void refreshOverview();
    void refreshGeneratorsTab();
    void refreshOrbitsTab();
    void refreshStabilizerTab();
    void refreshBsgsTab();
    void updateMappingDisplay();
    void updateOrbitPointsList();
    void updateStabilizerPreview();
    void updateManualChainTable();

    void onCreateGroupClicked();
    void onAddGeneratorClicked();
    void onGeneratorSelectionChanged();
    void onOrbitSelectionChanged();
    void onOrbitPointSelectionChanged();
    void onPointSpinChanged(int value);
    void onAddBasePointClicked();
    void onUndoBasePointClicked();
    void onClearBaseClicked();

    void selectPoint(std::optional<Groups::Point> point);
    [[nodiscard]] std::optional<std::size_t> orbitContaining(Groups::Point point) const;
    void setStatusMessage(const QString& message, bool error = false);

    Groups::GroupSession* m_session{nullptr};
    bool m_updating{false};

    std::optional<Groups::Point> m_selectedPoint;
    std::optional<std::size_t> m_selectedOrbitIndex;
    std::optional<std::size_t> m_selectedGeneratorIndex;

    // Track active graph identity/order to update the default construction
    // degree only when the graph changes, not on every color/revision refresh.
    std::string m_lastGraphId;
    std::size_t m_lastGraphVertexCount{0};
    bool m_hasGraphIdentity{false};

    // Header / construction
    QLabel* m_activeGraphLabel{nullptr};
    QSpinBox* m_degreeSpin{nullptr};
    QLineEdit* m_nameEdit{nullptr};
    QPushButton* m_createButton{nullptr};
    QLineEdit* m_cycleEdit{nullptr};
    QPushButton* m_addGeneratorButton{nullptr};
    QLabel* m_setupStatus{nullptr};

    // Overview
    QLabel* m_overviewName{nullptr};
    QLabel* m_overviewDegree{nullptr};
    QLabel* m_overviewGenerators{nullptr};
    QLabel* m_overviewOrder{nullptr};
    QLabel* m_overviewOrbits{nullptr};
    QLabel* m_overviewTrivial{nullptr};
    QLabel* m_overviewManualBase{nullptr};
    QLabel* m_verificationLabel{nullptr};
    QLabel* m_verificationNote{nullptr};

    // Tabs
    QTabWidget* m_tabs{nullptr};

    // Generators tab
    QTableWidget* m_generatorsTable{nullptr};
    QPlainTextEdit* m_mappingDisplay{nullptr};

    // Orbits tab
    QListWidget* m_orbitsList{nullptr};
    QListWidget* m_orbitPointsList{nullptr};
    QLabel* m_orbitInfoLabel{nullptr};

    // Stabilizer & manual base tab
    QSpinBox* m_pointSpin{nullptr};
    QPushButton* m_addBaseButton{nullptr};
    QLabel* m_stabilizerOrderLabel{nullptr};
    QLabel* m_stabilizerOrbitLabel{nullptr};
    QLabel* m_stabilizerSizeLabel{nullptr};
    QLabel* m_stabilizerIdentityLabel{nullptr};
    QLabel* m_stabilizerTrivialLabel{nullptr};
    QLabel* m_stabilizerOrbitsLabel{nullptr};
    QLabel* m_manualBaseLabel{nullptr};
    QLabel* m_manualBaseStatusLabel{nullptr};
    QTableWidget* m_manualChainTable{nullptr};
    QPushButton* m_undoBaseButton{nullptr};
    QPushButton* m_clearBaseButton{nullptr};

    // BSGS tab
    QLabel* m_bsgsSummaryLabel{nullptr};
    QLabel* m_bsgsBaseLabel{nullptr};
    QLabel* m_bsgsStrongLabel{nullptr};
    QTableWidget* m_bsgsTable{nullptr};
    QLabel* m_bsgsCheckLabel{nullptr};
};

} // namespace QuasiLab::UI
