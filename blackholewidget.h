#ifndef BLACKHOLEWIDGET_H
#define BLACKHOLEWIDGET_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions_4_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLBuffer>
#include <QOpenGLVertexArrayObject>
#include <QOpenGLTexture>
#include <QMatrix4x4>
#include <QVector3D>
#include <QVector4D>
#include <QTimer>
#include <QElapsedTimer>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QtMath>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

struct Camera {
    QVector3D target = QVector3D(0.0f, 0.0f, 0.0f);
    float radius = 6.34194e10f;
    float minRadius = 1e10f, maxRadius = 1e12f;

    float azimuth = 0.0f;
    float elevation = M_PI / 2.0f;

    float orbitSpeed = 0.01f;
    float panSpeed = 0.01f;
    double zoomSpeed = 25e9f;

    bool dragging = false;
    bool panning = false;
    bool moving = false;

    QVector3D position() const;
    void update();
};

struct BlackHole {
    QVector3D position;
    double mass;
    double radius;
    double r_s;

    // Constants - moved here to be accessible
    static constexpr double c = 299792458.0;
    static constexpr double G = 6.67430e-11;

    BlackHole(QVector3D pos, float m);
    bool intercept(float px, float py, float pz) const;
};

struct ObjectData {
    QVector4D posRadius; // xyz = position, w = radius
    QVector4D color;     // rgb = color, a = unused
    float mass;
    QVector3D velocity = QVector3D(0.0f, 0.0f, 0.0f);
};

class BlackHoleWidget : public QOpenGLWidget, protected QOpenGLFunctions_4_3_Core
{
    Q_OBJECT

public:
    explicit BlackHoleWidget(QWidget *parent = nullptr);
    ~BlackHoleWidget();

    // Public interface
    void setGravityEnabled(bool enabled);
    void resetCamera();
    void setComputeResolution(int width, int height);
    void setZoom(int value); // 1-100
    void setOrbitSpeed(int value); // 1-100
    int getFPS() const { return m_currentFPS; }

signals:
    void cameraPositionChanged(const QVector3D &position);

protected:
    // QOpenGLWidget overrides
    void initializeGL() override;
    void paintGL() override;
    void resizeGL(int width, int height) override;

    // Event handlers
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;

private slots:
    void animate();
    void updateFPS();

private:
    // Initialization methods
    void createShaderPrograms();
    void createGridShader();
    void createComputeShader();
    void createBuffers();
    void createTextures();
    void createDebugTexture();
    void setupGeometry();

    // Shader management
    QOpenGLShaderProgram* createShaderProgram(const QString &vertexPath, const QString &fragmentPath);
    QOpenGLShaderProgram* createComputeProgram(const QString &computePath);
    QString loadShaderSource(const QString &path);

    // Rendering methods
    void dispatchCompute();
    void drawFullScreenQuad();
    void generateGrid();
    void drawGrid();
    void updatePhysics(double deltaTime);

    // Uniform buffer management
    void uploadCameraUBO();
    void uploadDiskUBO();
    void uploadObjectsUBO();
    void createComputeTexture();
    void createBlackHoleTexture();

    // Member variables
    Camera m_camera;
    BlackHole m_sagA;
    std::vector<ObjectData> m_objects;
    bool m_gravityEnabled;

    // OpenGL objects
    QOpenGLShaderProgram *m_shaderProgram;
    QOpenGLShaderProgram *m_gridShaderProgram;
    QOpenGLShaderProgram *m_computeProgram;

    QOpenGLVertexArrayObject m_quadVAO;
    QOpenGLVertexArrayObject m_gridVAO;
    QOpenGLBuffer m_quadVBO;
    QOpenGLBuffer m_gridVBO;
    QOpenGLBuffer m_gridEBO;

    QOpenGLTexture *m_texture;

    // Uniform buffer objects
    QOpenGLBuffer m_cameraUBO;
    QOpenGLBuffer m_diskUBO;
    QOpenGLBuffer m_objectsUBO;

    // Grid data
    std::vector<QVector3D> m_gridVertices;
    std::vector<unsigned int> m_gridIndices;
    int m_gridIndexCount;

    // Timing and animation
    QTimer *m_animationTimer;
    QTimer *m_fpsTimer;
    QElapsedTimer m_frameTimer;
    QElapsedTimer m_lastTime;
    int m_frameCount;
    int m_currentFPS;

    // Rendering settings
    int m_computeWidth;
    int m_computeHeight;
    int m_windowWidth;
    int m_windowHeight;

    // Mouse interaction
    QPoint m_lastMousePos;
    bool m_leftMousePressed;
    bool m_rightMousePressed;

    // Constants - moved to BlackHole struct
    // static constexpr double c = 299792458.0;
    // static constexpr double G = 6.67430e-11;
};

#endif // BLACKHOLEWIDGET_H
