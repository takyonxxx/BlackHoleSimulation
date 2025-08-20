#include "mainwindow.h"
#include "blackholewidget.h"
#include <QApplication>
#include <QMenuBar>
#include <QToolBar>
#include <QStatusBar>
#include <QDockWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QSlider>
#include <QSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include <QTimer>
#include <QMessageBox>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_blackHoleWidget(nullptr)
    , m_fpsTimer(new QTimer(this))
{
    setWindowTitle("Black Hole Simulation - Qt6 OpenGL");
    setMinimumSize(800, 600);
    resize(1200, 800);

    // Create central widget
    m_blackHoleWidget = new BlackHoleWidget(this);
    setCentralWidget(m_blackHoleWidget);

    // Create UI components
    createMenus();
    createToolBars();
    createStatusBar();
    createDockWidgets();
    setupConnections();

    // Setup FPS timer
    m_fpsTimer->setInterval(1000); // Update every second
    connect(m_fpsTimer, &QTimer::timeout, this, &MainWindow::updateFPS);
    m_fpsTimer->start();
}

MainWindow::~MainWindow()
{
}

void MainWindow::createMenus()
{
    // File menu
    QMenu *fileMenu = menuBar()->addMenu("&File");
    
    m_exitAction = new QAction("E&xit", this);
    m_exitAction->setShortcut(QKeySequence::Quit);
    m_exitAction->setStatusTip("Exit the application");
    connect(m_exitAction, &QAction::triggered, this, &QWidget::close);
    fileMenu->addAction(m_exitAction);

    // View menu
    QMenu *viewMenu = menuBar()->addMenu("&View");
    
    m_resetCameraAction = new QAction("&Reset Camera", this);
    m_resetCameraAction->setShortcut(QKeySequence("R"));
    m_resetCameraAction->setStatusTip("Reset camera to default position");
    connect(m_resetCameraAction, &QAction::triggered, this, &MainWindow::resetCamera);
    viewMenu->addAction(m_resetCameraAction);

    // Simulation menu
    QMenu *simulationMenu = menuBar()->addMenu("&Simulation");
    
    m_toggleGravityAction = new QAction("Toggle &Gravity", this);
    m_toggleGravityAction->setShortcut(QKeySequence("G"));
    m_toggleGravityAction->setStatusTip("Toggle gravity simulation on/off");
    m_toggleGravityAction->setCheckable(true);
    m_toggleGravityAction->setChecked(true);
    connect(m_toggleGravityAction, &QAction::triggered, this, &MainWindow::toggleGravity);
    simulationMenu->addAction(m_toggleGravityAction);

    // Help menu
    QMenu *helpMenu = menuBar()->addMenu("&Help");
    
    m_aboutAction = new QAction("&About", this);
    m_aboutAction->setStatusTip("Show information about the application");
    connect(m_aboutAction, &QAction::triggered, this, &MainWindow::aboutApplication);
    helpMenu->addAction(m_aboutAction);
    
    m_aboutQtAction = new QAction("About &Qt", this);
    m_aboutQtAction->setStatusTip("Show information about Qt");
    connect(m_aboutQtAction, &QAction::triggered, this, &MainWindow::aboutQt);
    helpMenu->addAction(m_aboutQtAction);
}

void MainWindow::createToolBars()
{
    QToolBar *mainToolBar = addToolBar("Main");
    mainToolBar->addAction(m_resetCameraAction);
    mainToolBar->addSeparator();
    mainToolBar->addAction(m_toggleGravityAction);
}

void MainWindow::createStatusBar()
{
    m_fpsLabel = new QLabel("FPS: 0");
    m_fpsLabel->setMinimumWidth(80);
    statusBar()->addWidget(m_fpsLabel);
    
    m_positionLabel = new QLabel("Position: (0, 0, 0)");
    m_positionLabel->setMinimumWidth(200);
    statusBar()->addPermanentWidget(m_positionLabel);
    
    statusBar()->showMessage("Ready");
}

void MainWindow::createDockWidgets()
{
    // Create controls dock widget
    QDockWidget *controlsDock = new QDockWidget("Controls", this);
    controlsDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    
    QWidget *controlsWidget = new QWidget;
    QVBoxLayout *controlsLayout = new QVBoxLayout(controlsWidget);
    
    // Simulation group
    QGroupBox *simulationGroup = new QGroupBox("Simulation");
    QVBoxLayout *simLayout = new QVBoxLayout(simulationGroup);
    
    m_gravityCheckBox = new QCheckBox("Enable Gravity");
    m_gravityCheckBox->setChecked(true);
    simLayout->addWidget(m_gravityCheckBox);
    
    m_resetButton = new QPushButton("Reset Camera");
    simLayout->addWidget(m_resetButton);
    
    controlsLayout->addWidget(simulationGroup);
    
    // Camera group
    QGroupBox *cameraGroup = new QGroupBox("Camera");
    QGridLayout *cameraLayout = new QGridLayout(cameraGroup);
    
    cameraLayout->addWidget(new QLabel("Zoom:"), 0, 0);
    m_zoomSlider = new QSlider(Qt::Horizontal);
    m_zoomSlider->setRange(1, 100);
    m_zoomSlider->setValue(50);
    cameraLayout->addWidget(m_zoomSlider, 0, 1);
    
    cameraLayout->addWidget(new QLabel("Orbit Speed:"), 1, 0);
    m_orbitSpeedSlider = new QSlider(Qt::Horizontal);
    m_orbitSpeedSlider->setRange(1, 100);
    m_orbitSpeedSlider->setValue(50);
    cameraLayout->addWidget(m_orbitSpeedSlider, 1, 1);
    
    controlsLayout->addWidget(cameraGroup);
    
    // Rendering group
    QGroupBox *renderGroup = new QGroupBox("Rendering");
    QGridLayout *renderLayout = new QGridLayout(renderGroup);
    
    renderLayout->addWidget(new QLabel("Compute Width:"), 0, 0);
    m_computeWidthSpinBox = new QSpinBox;
    m_computeWidthSpinBox->setRange(100, 1920);
    m_computeWidthSpinBox->setValue(800);
    renderLayout->addWidget(m_computeWidthSpinBox, 0, 1);

    renderLayout->addWidget(new QLabel("Compute Height:"), 1, 0);
    m_computeHeightSpinBox = new QSpinBox;
    m_computeHeightSpinBox->setRange(100, 1080);
    m_computeHeightSpinBox->setValue(600);
    renderLayout->addWidget(m_computeHeightSpinBox, 1, 1);
    
    controlsLayout->addWidget(renderGroup);
    
    controlsLayout->addStretch();
    
    controlsDock->setWidget(controlsWidget);
    addDockWidget(Qt::RightDockWidgetArea, controlsDock);
}

void MainWindow::setupConnections()
{
    // Connect controls to black hole widget
    connect(m_gravityCheckBox, &QCheckBox::toggled, this, &MainWindow::toggleGravity);
    connect(m_resetButton, &QPushButton::clicked, this, &MainWindow::resetCamera);
    
    connect(m_zoomSlider, &QSlider::valueChanged, m_blackHoleWidget, &BlackHoleWidget::setZoom);
    connect(m_orbitSpeedSlider, &QSlider::valueChanged, m_blackHoleWidget, &BlackHoleWidget::setOrbitSpeed);
    
    connect(m_computeWidthSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::changeComputeResolution);
    connect(m_computeHeightSpinBox, QOverload<int>::of(&QSpinBox::valueChanged),
            this, &MainWindow::changeComputeResolution);
    
    // Connect black hole widget signals
    connect(m_blackHoleWidget, &BlackHoleWidget::cameraPositionChanged,
            [this](const QVector3D &pos) {
                m_positionLabel->setText(QString("Position: (%1, %2, %3)")
                                       .arg(pos.x(), 0, 'e', 2)
                                       .arg(pos.y(), 0, 'e', 2)
                                       .arg(pos.z(), 0, 'e', 2));
            });
    
    // Sync checkbox with action
    connect(m_toggleGravityAction, &QAction::toggled, m_gravityCheckBox, &QCheckBox::setChecked);
    connect(m_gravityCheckBox, &QCheckBox::toggled, m_toggleGravityAction, &QAction::setChecked);
}

void MainWindow::toggleGravity(bool enabled)
{
    if (m_blackHoleWidget) {
        m_blackHoleWidget->setGravityEnabled(enabled);
    }
    statusBar()->showMessage(enabled ? "Gravity enabled" : "Gravity disabled", 2000);
}

void MainWindow::resetCamera()
{
    if (m_blackHoleWidget) {
        m_blackHoleWidget->resetCamera();
    }
    statusBar()->showMessage("Camera reset", 2000);
}

void MainWindow::changeComputeResolution()
{
    if (m_blackHoleWidget) {
        m_blackHoleWidget->setComputeResolution(m_computeWidthSpinBox->value(),
                                              m_computeHeightSpinBox->value());
    }
}

void MainWindow::updateFPS()
{
    if (m_blackHoleWidget) {
        int fps = m_blackHoleWidget->getFPS();
        m_fpsLabel->setText(QString("FPS: %1").arg(fps));
    }
}

void MainWindow::aboutQt()
{
    QMessageBox::aboutQt(this);
}

void MainWindow::aboutApplication()
{
    QMessageBox::about(this, "About Black Hole Simulation",
                       "<h2>Black Hole Simulation</h2>"
                       "<p>Real-time black hole visualization with OpenGL.</p>"
                       "<p><b>Developer:</b> Türkay Biliyor</p>"
                       "<p><b>GitHub:</b> <a href='https://github.com/takyonxxx?tab=repositories'>github.com/takyonxxx</a></p>"
                       "<p><b>Controls:</b></p>"
                       "<p>• Left mouse: Orbit camera<br>"
                       "• Mouse wheel: Zoom<br>"
                       "• G key: Toggle gravity<br>"
                       "• R key: Reset camera</p>"
                       "<p>Built with Qt6 and OpenGL 4.3</p>");
}
