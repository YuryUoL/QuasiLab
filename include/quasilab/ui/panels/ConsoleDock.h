#pragma once

#include <QDockWidget>

class QPlainTextEdit;
class QLineEdit;

namespace QuasiLab::UI {

class ConsoleDock : public QDockWidget {
    Q_OBJECT

public:
    explicit ConsoleDock(QWidget* parent = nullptr);
    ~ConsoleDock() override = default;

    void appendOutput(const QString& text);
    void clearOutput();

signals:
    void commandEntered(const QString& cmd);

private slots:
    void onReturnPressed();

private:
    void setupUi();

    QPlainTextEdit* m_output{nullptr};
    QLineEdit* m_input{nullptr};
};

} // namespace QuasiLab::UI