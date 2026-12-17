#pragma once

#include <QDockWidget>

class QLabel;
class QPushButton;
class QPlainTextEdit;

namespace QuasiLab::UI {

class DebuggerDock : public QDockWidget {
    Q_OBJECT

public:
    explicit DebuggerDock(QWidget* parent = nullptr);
    ~DebuggerDock() override = default;

    void setAlgorithmName(const QString& name);
    void setStepNumber(int step);
    void logMessage(const QString& msg);

signals:
    void runRequested();
    void stepRequested();
    void pauseRequested();
    void resetRequested();

private:
    void setupUi();

    QLabel* m_statusLabel{nullptr};
    QLabel* m_stepLabel{nullptr};
    QPlainTextEdit* m_historyView{nullptr};
};

} // namespace QuasiLab::UI