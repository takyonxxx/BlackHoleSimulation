#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QAction>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QTimer>

QT_BEGIN_NAMESPACE
class QAction;
class QMenu;
QT_END_NAMESPACE

class BlackHoleWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void toggleGravity(bool enabled);
    void resetCamera();
    void changeComputeResolution();
    void updateFPS();
    void aboutQt();
    void aboutApplication();

private:
    void createMenus();
    void createToolBars();
    void createStatusBar();
    void createDockWidgets();
    void setupConnections();

    // Central widget
    BlackHoleWidget *m_blackHoleWidget;
    
    // UI elements
    QAction *m_exitAction;
    QAction *m_aboutAction;
    QAction *m_aboutQtAction;
    QAction *m_resetCameraAction;
    QAction *m_toggleGravityAction;
    
    // Control widgets
    QCheckBox *m_gravityCheckBox;
    QPushButton *m_resetButton;
    QSlider *m_zoomSlider;
    QSpinBox *m_computeWidthSpinBox;
    QSpinBox *m_computeHeightSpinBox;
    QSlider *m_orbitSpeedSlider;
    
    // Status bar
    QLabel *m_fpsLabel;
    QLabel *m_positionLabel;
    QTimer *m_fpsTimer;
};

#endif // MAINWINDOW_H