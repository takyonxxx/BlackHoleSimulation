#include "blackholewidget.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QDebug>
#include <QMatrix4x4>
#include <QtMath>
#include <QOpenGLContext>
#include <random>

// Camera implementation
QVector3D Camera::position() const {
    float clampedElevation = qBound(0.01f, elevation, float(M_PI) - 0.01f);
    return QVector3D(
        radius * qSin(clampedElevation) * qCos(azimuth),
        radius * qCos(clampedElevation),
        radius * qSin(clampedElevation) * qSin(azimuth)
        );
}

void Camera::update() {
    target = QVector3D(0.0f, 0.0f, 0.0f);
    moving = dragging || panning;
}

// BlackHole implementation
BlackHole::BlackHole(QVector3D pos, float m) : position(pos), mass(m) {
    r_s = 2.0 * G * mass / (c * c);
}

bool BlackHole::intercept(float px, float py, float pz) const {
    double dx = double(px) - double(position.x());
    double dy = double(py) - double(position.y());
    double dz = double(pz) - double(position.z());
    double dist2 = dx * dx + dy * dy + dz * dz;
    return dist2 < r_s * r_s;
}

// BlackHoleWidget implementation
BlackHoleWidget::BlackHoleWidget(QWidget *parent)
    : QOpenGLWidget(parent)
    , m_sagA(QVector3D(0.0f, 0.0f, 0.0f), 8.54e36f)
    , m_gravityEnabled(true)
    , m_shaderProgram(nullptr)
    , m_gridShaderProgram(nullptr)
    , m_computeProgram(nullptr)
    , m_texture(nullptr)
    , m_animationTimer(new QTimer(this))
    , m_fpsTimer(new QTimer(this))
    , m_frameCount(0)
    , m_currentFPS(0)
    , m_computeWidth(800)
    , m_computeHeight(600)
    , m_windowWidth(800)
    , m_windowHeight(600)
    , m_leftMousePressed(false)
    , m_rightMousePressed(false)
{
    // Initialize objects
    m_objects = {
        { QVector4D(4e11f, 0.0f, 0.0f, 4e10f), QVector4D(1,1,0,1), 1.98892e30f },
        { QVector4D(0.0f, 0.0f, 4e11f, 4e10f), QVector4D(1,0,0,1), 1.98892e30f },
        { QVector4D(0.0f, 0.0f, 0.0f, static_cast<float>(m_sagA.r_s)), QVector4D(0,0,0,1), static_cast<float>(m_sagA.mass) }
    };

    // Setup timers
    connect(m_animationTimer, &QTimer::timeout, this, &BlackHoleWidget::animate);
    connect(m_fpsTimer, &QTimer::timeout, this, &BlackHoleWidget::updateFPS);

    m_animationTimer->start(16); // ~60 FPS
    m_fpsTimer->start(1000); // Update FPS every second

    m_frameTimer.start();
    m_lastTime.start();

    setFocusPolicy(Qt::StrongFocus);
}

BlackHoleWidget::~BlackHoleWidget()
{
    makeCurrent();

    delete m_shaderProgram;
    delete m_gridShaderProgram;
    delete m_computeProgram;
    delete m_texture;

    doneCurrent();
}

void BlackHoleWidget::initializeGL()
{
    initializeOpenGLFunctions();

    // OpenGL settings
    glEnable(GL_DEPTH_TEST);
    glClearColor(0.01f, 0.01f, 0.1f, 1.0f);

    createShaderPrograms();
    createBuffers();
    createTextures();
    setupGeometry();
    generateGrid();
}

void BlackHoleWidget::createDebugTexture()
{
    if (m_texture) {
        delete m_texture;
        m_texture = nullptr;
    }

    QImage debugImage(m_computeWidth, m_computeHeight, QImage::Format_RGBA8888);
    debugImage.fill(Qt::black);

    for (int y = 0; y < m_computeHeight; ++y) {
        for (int x = 0; x < m_computeWidth; ++x) {
            float u = float(x) / float(m_computeWidth - 1);
            float v = float(y) / float(m_computeHeight - 1);

            float r = u;
            float g = v;
            float b = 0.5f + 0.5f * qSin(u * 20.0f) * qSin(v * 20.0f);

            if ((x % 50 < 10 && y % 50 < 10)) {
                r = g = b = 1.0f;
            }

            if (x < 5 || x >= m_computeWidth - 5 || y < 5 || y >= m_computeHeight - 5) {
                r = 1.0f; g = 1.0f; b = 0.0f;
            }

            QColor color;
            color.setRgbF(qBound(0.0f, r, 1.0f),
                          qBound(0.0f, g, 1.0f),
                          qBound(0.0f, b, 1.0f),
                          1.0f);
            debugImage.setPixelColor(x, y, color);
        }
    }

    m_texture = new QOpenGLTexture(debugImage);
    m_texture->setMinificationFilter(QOpenGLTexture::Linear);
    m_texture->setMagnificationFilter(QOpenGLTexture::Linear);
    m_texture->setWrapMode(QOpenGLTexture::ClampToEdge);
}

void BlackHoleWidget::createShaderPrograms()
{
    // Create basic vertex/fragment shaders for quad rendering
    m_shaderProgram = new QOpenGLShaderProgram(this);

    QString vertexSource = R"(
        #version 430 core
        layout (location = 0) in vec2 aPos;
        layout (location = 1) in vec2 aTexCoord;
        out vec2 TexCoord;

        void main() {
            gl_Position = vec4(aPos, 0.0, 1.0);
            TexCoord = aTexCoord;
        }
    )";

    QString fragmentSource = R"(
        #version 430 core
        in vec2 TexCoord;
        out vec4 FragColor;
        uniform sampler2D screenTexture;

        void main() {
            vec4 texColor = texture(screenTexture, TexCoord);
            FragColor = texColor;
        }
    )";

    if (!m_shaderProgram->addShaderFromSourceCode(QOpenGLShader::Vertex, vertexSource)) {
        qWarning() << "Failed to compile vertex shader:" << m_shaderProgram->log();
        return;
    }

    if (!m_shaderProgram->addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentSource)) {
        qWarning() << "Failed to compile fragment shader:" << m_shaderProgram->log();
        return;
    }

    if (!m_shaderProgram->link()) {
        qWarning() << "Failed to link shader program:" << m_shaderProgram->log();
        return;
    }

    createGridShader();
    createComputeShader();
}

void BlackHoleWidget::createGridShader()
{
    m_gridShaderProgram = new QOpenGLShaderProgram(this);

    QString gridVertexSource = R"(
        #version 430 core
        layout (location = 0) in vec3 aPos;
        uniform mat4 viewProj;
        void main() {
            gl_Position = viewProj * vec4(aPos, 1.0);
        }
    )";

    QString gridFragmentSource = R"(
        #version 430 core
        out vec4 FragColor;
        void main() {
            FragColor = vec4(0.3, 0.7, 1.0, 0.8);
        }
    )";

    if (!m_gridShaderProgram->addShaderFromSourceCode(QOpenGLShader::Vertex, gridVertexSource)) {
        qWarning() << "Failed to compile grid vertex shader:" << m_gridShaderProgram->log();
        return;
    }

    if (!m_gridShaderProgram->addShaderFromSourceCode(QOpenGLShader::Fragment, gridFragmentSource)) {
        qWarning() << "Failed to compile grid fragment shader:" << m_gridShaderProgram->log();
        return;
    }

    if (!m_gridShaderProgram->link()) {
        qWarning() << "Failed to link grid shader program:" << m_gridShaderProgram->log();
        return;
    }
}

void BlackHoleWidget::createComputeShader()
{
    m_computeProgram = new QOpenGLShaderProgram(this);

    QString computeSource = R"(
        #version 430 core
        layout(local_size_x = 16, local_size_y = 16) in;
        layout(rgba8, binding = 0) uniform writeonly image2D outputImage;

        layout(std140, binding = 1) uniform CameraUBO {
            vec3 cameraPos;
            float _pad0;
            vec3 cameraRight;
            float _pad1;
            vec3 cameraUp;
            float _pad2;
            vec3 cameraForward;
            float _pad3;
            float tanHalfFov;
            float aspect;
            bool moving;
            int _pad4;
        };

        const float c = 299792458.0;
        const float G = 6.67430e-11;
        const float PI = 3.14159265359;
        const int MAX_STEPS = 200;
        const float STEP_SIZE = 1e9;

        const vec3 blackHolePos = vec3(0.0, 0.0, 0.0);
        const float blackHoleMass = 8.54e36;
        const float rs = 2.0 * G * blackHoleMass / (c * c);

        const float diskInner = rs * 3.0;
        const float diskOuter = rs * 12.0;
        const float diskThickness = rs * 0.1;

        vec3 rayDirection(vec2 screenPos) {
            vec2 ndc = screenPos * 2.0 - 1.0;
            ndc.x *= aspect;
            vec3 rayDir = normalize(cameraForward + ndc.x * tanHalfFov * cameraRight + ndc.y * tanHalfFov * cameraUp);
            return rayDir;
        }

        vec3 gravitationalAcceleration(vec3 pos, vec3 vel) {
            float r = length(pos);
            if (r < rs * 1.1) return vec3(0.0);

            vec3 rHat = pos / r;
            float vr = dot(vel, rHat);
            vec3 vTangential = vel - vr * rHat;

            float factor = G * blackHoleMass / (r * r);
            vec3 acc = -factor * rHat / r;

            float gamma = 1.0 / sqrt(1.0 - dot(vel, vel) / (c * c));
            float correction = 1.0 + 1.5 * rs / r;

            return acc * correction * gamma;
        }

        vec3 accretionDiskColor(float radius) {
            float temp = 6000.0 * pow(rs / radius, 0.75);
            temp = clamp(temp, 1000.0, 50000.0);

            float t = temp / 10000.0;
            vec3 color;

            if (t < 0.5) {
                color = mix(vec3(1.0, 0.2, 0.0), vec3(1.0, 0.7, 0.0), t * 2.0);
            } else {
                color = mix(vec3(1.0, 0.7, 0.0), vec3(0.8, 0.9, 1.0), (t - 0.5) * 2.0);
            }

            float flicker = 0.9 + 0.1 * sin(radius * 0.001 + temp * 0.0001);
            return color * flicker;
        }

        vec3 raytrace(vec3 origin, vec3 direction) {
            vec3 pos = origin;
            vec3 vel = direction * c;

            float totalTime = 0.0;
            const float maxTime = 1e-6;
            const float dt = STEP_SIZE / c;

            for (int step = 0; step < MAX_STEPS; ++step) {
                float distToBlackHole = length(pos - blackHolePos);

                if (distToBlackHole < rs * 1.1) {
                    return vec3(0.0, 0.0, 0.0);
                }

                if (distToBlackHole >= diskInner && distToBlackHole <= diskOuter) {
                    float y = pos.y - blackHolePos.y;
                    if (abs(y) < diskThickness) {
                        float diskRadius = length(pos.xz - blackHolePos.xz);
                        if (diskRadius >= diskInner && diskRadius <= diskOuter) {
                            vec3 diskColor = accretionDiskColor(diskRadius);
                            float intensity = 1.0 - smoothstep(diskInner, diskOuter, diskRadius);
                            intensity *= exp(-abs(y) / diskThickness);
                            return diskColor * intensity * 2.0;
                        }
                    }
                }

                vec3 acceleration = gravitationalAcceleration(pos - blackHolePos, vel);
                vel += acceleration * dt;
                pos += vel * dt;
                totalTime += dt;

                if (distToBlackHole > 1e13) {
                    break;
                }

                if (totalTime > maxTime) {
                    break;
                }
            }

            float starSeed = dot(direction, vec3(12.9898, 78.233, 37.719));
            float starNoise = fract(sin(starSeed) * 43758.5453);

            if (starNoise > 0.9998) {
                float brightness = (starNoise - 0.9998) * 500.0;
                return vec3(brightness);
            }

            float bgIntensity = 0.02 + 0.01 * (0.5 + 0.5 * sin(direction.x * 2.0) * sin(direction.y * 3.0));
            return vec3(bgIntensity * 0.2, bgIntensity * 0.3, bgIntensity * 0.8);
        }

        void main() {
            ivec2 coord = ivec2(gl_GlobalInvocationID.xy);
            ivec2 size = imageSize(outputImage);

            if (coord.x >= size.x || coord.y >= size.y) return;

            vec2 uv = vec2(coord) / vec2(size);
            vec3 rayDir = rayDirection(uv);

            vec3 color = raytrace(cameraPos, rayDir);

            color = color / (color + vec3(1.0));
            color = pow(color, vec3(1.0/2.2));

            imageStore(outputImage, coord, vec4(color, 1.0));
        }
    )";

    if (!m_computeProgram->addShaderFromSourceCode(QOpenGLShader::Compute, computeSource)) {
        qWarning() << "Failed to compile compute shader:" << m_computeProgram->log();
        delete m_computeProgram;
        m_computeProgram = nullptr;
        return;
    }

    if (!m_computeProgram->link()) {
        qWarning() << "Failed to link compute shader program:" << m_computeProgram->log();
        delete m_computeProgram;
        m_computeProgram = nullptr;
        return;
    }
}

void BlackHoleWidget::resizeGL(int width, int height)
{
    m_windowWidth = width;
    m_windowHeight = height;
    glViewport(0, 0, width, height);
}

void BlackHoleWidget::createBuffers()
{
    m_cameraUBO.create();
    m_cameraUBO.bind();
    m_cameraUBO.allocate(128);
    m_cameraUBO.release();
    glBindBufferBase(GL_UNIFORM_BUFFER, 1, m_cameraUBO.bufferId());

    m_diskUBO.create();
    m_diskUBO.bind();
    m_diskUBO.allocate(64);
    m_diskUBO.release();
    glBindBufferBase(GL_UNIFORM_BUFFER, 2, m_diskUBO.bufferId());

    m_objectsUBO.create();
    m_objectsUBO.bind();
    m_objectsUBO.allocate(1024);
    m_objectsUBO.release();
    glBindBufferBase(GL_UNIFORM_BUFFER, 3, m_objectsUBO.bufferId());
}

void BlackHoleWidget::createTextures()
{
    createDebugTexture();
}

void BlackHoleWidget::setupGeometry()
{
    float quadVertices[] = {
        -1.0f,  1.0f,  0.0f, 1.0f,
        -1.0f, -1.0f,  0.0f, 0.0f,
        1.0f, -1.0f,  1.0f, 0.0f,

        -1.0f,  1.0f,  0.0f, 1.0f,
        1.0f, -1.0f,  1.0f, 0.0f,
        1.0f,  1.0f,  1.0f, 1.0f
    };

    m_quadVAO.create();
    m_quadVAO.bind();

    m_quadVBO.create();
    m_quadVBO.bind();
    m_quadVBO.allocate(quadVertices, sizeof(quadVertices));

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));

    m_quadVAO.release();
}

void BlackHoleWidget::dispatchCompute()
{
    if (!m_computeProgram) {
        return;
    }
    // Compute shader currently disabled for stability
    return;
}

void BlackHoleWidget::createComputeTexture()
{
    if (m_texture) {
        delete m_texture;
        m_texture = nullptr;
    }

    QImage testImage(m_computeWidth, m_computeHeight, QImage::Format_RGBA8888);

    static std::random_device rd;
    static std::mt19937 gen(rd());
    static std::uniform_int_distribution<> starDist(0, 999);

    for (int y = 0; y < m_computeHeight; ++y) {
        for (int x = 0; x < m_computeWidth; ++x) {
            float u = float(x) / float(m_computeWidth - 1);
            float v = float(y) / float(m_computeHeight - 1);

            float centerX = 0.5f;
            float centerY = 0.5f;
            float dist = qSqrt((u - centerX) * (u - centerX) + (v - centerY) * (v - centerY));

            QColor color;
            if (dist < 0.1f) {
                color = QColor(0, 0, 0);
            } else if (dist < 0.3f) {
                float intensity = (0.3f - dist) / 0.2f;
                color = QColor::fromRgbF(intensity, intensity * 0.5f, 0.0f);
            } else {
                color = QColor::fromRgbF(0.01f, 0.01f, 0.1f);

                if (starDist(gen) > 998) {
                    color = QColor(255, 255, 255);
                }
            }

            testImage.setPixelColor(x, y, color);
        }
    }

    m_texture = new QOpenGLTexture(testImage);
    m_texture->setMinificationFilter(QOpenGLTexture::Linear);
    m_texture->setMagnificationFilter(QOpenGLTexture::Linear);
}

void BlackHoleWidget::uploadCameraUBO()
{
    struct CameraData {
        QVector3D pos; float _pad0;
        QVector3D right; float _pad1;
        QVector3D up; float _pad2;
        QVector3D forward; float _pad3;
        float tanHalfFov;
        float aspect;
        int moving;
        int _pad4;
    } data;

    QVector3D forward = (m_camera.target - m_camera.position()).normalized();
    QVector3D worldUp = QVector3D(0, 1, 0);
    QVector3D right = QVector3D::crossProduct(forward, worldUp).normalized();
    QVector3D up = QVector3D::crossProduct(right, forward);

    data.pos = m_camera.position();
    data.right = right;
    data.up = up;
    data.forward = forward;
    data.tanHalfFov = qTan(qDegreesToRadians(60.0f * 0.5f));
    data.aspect = float(m_windowWidth) / float(m_windowHeight);
    data.moving = m_camera.moving ? 1 : 0;

    m_cameraUBO.bind();
    m_cameraUBO.write(0, &data, sizeof(data));
    m_cameraUBO.release();
}

void BlackHoleWidget::drawFullScreenQuad()
{
    if (!m_shaderProgram || !m_texture) return;
}

void BlackHoleWidget::generateGrid()
{
    const int gridSize = 20;
    const float spacing = 1e11f;

    m_gridVertices.clear();
    m_gridIndices.clear();

    for (int z = 0; z <= gridSize; ++z) {
        for (int x = 0; x <= gridSize; ++x) {
            float worldX = (x - gridSize/2) * spacing;
            float worldZ = (z - gridSize/2) * spacing;
            float worldY = 0.0f;

            float dist = qSqrt(worldX*worldX + worldZ*worldZ);
            if (dist > 0) {
                float rs = 2.0 * BlackHole::G * m_sagA.mass / (BlackHole::c * BlackHole::c);
                if (dist > rs) {
                    worldY = -rs * rs / dist * 0.5f;
                }
            }

            m_gridVertices.push_back(QVector3D(worldX, worldY, worldZ));
        }
    }

    for (int z = 0; z < gridSize; ++z) {
        for (int x = 0; x < gridSize; ++x) {
            int i = z * (gridSize + 1) + x;

            m_gridIndices.push_back(i);
            m_gridIndices.push_back(i + 1);

            m_gridIndices.push_back(i);
            m_gridIndices.push_back(i + gridSize + 1);
        }
    }

    m_gridIndexCount = m_gridIndices.size();

    if (m_gridVAO.isCreated()) {
        m_gridVAO.bind();

        m_gridVBO.bind();
        m_gridVBO.allocate(m_gridVertices.data(), m_gridVertices.size() * sizeof(QVector3D));

        m_gridEBO.bind();
        m_gridEBO.allocate(m_gridIndices.data(), m_gridIndices.size() * sizeof(unsigned int));

        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(QVector3D), nullptr);

        m_gridVAO.release();
    }
}

void BlackHoleWidget::drawGrid()
{
    if (!m_gridShaderProgram || m_gridIndexCount == 0) return;

    m_gridShaderProgram->bind();

    QMatrix4x4 view;
    view.lookAt(m_camera.position(), m_camera.target, QVector3D(0, 1, 0));

    QMatrix4x4 projection;
    projection.perspective(60.0f, float(m_windowWidth)/float(m_windowHeight), 1e10f, 1e14f);

    QMatrix4x4 viewProj = projection * view;
    m_gridShaderProgram->setUniformValue("viewProj", viewProj);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    m_gridVAO.bind();
    glDrawElements(GL_LINES, m_gridIndexCount, GL_UNSIGNED_INT, nullptr);
    m_gridVAO.release();

    glDisable(GL_BLEND);
    m_gridShaderProgram->release();
}

void BlackHoleWidget::updatePhysics(double deltaTime)
{
    if (!m_gravityEnabled) return;

    static double lastPhysicsTime = 0.0;
    static double accumulator = 0.0;

    accumulator += deltaTime;

    if (accumulator < 1.0/30.0) return;

    lastPhysicsTime += accumulator;
    accumulator = 0.0;

    for (auto& obj : m_objects) {
        if (&obj == &m_objects[0]) continue;

        float baseRadius = 4e11f;
        float angle = lastPhysicsTime * 0.1f + (&obj - m_objects.data()) * 2.0f;

        obj.posRadius.setX(baseRadius * qCos(angle));
        obj.posRadius.setZ(baseRadius * qSin(angle));
        obj.posRadius.setY(0.0f);
    }
}

void BlackHoleWidget::uploadDiskUBO() {}
void BlackHoleWidget::uploadObjectsUBO() {}

// Event handlers
void BlackHoleWidget::mousePressEvent(QMouseEvent *event)
{
    m_lastMousePos = event->pos();

    if (event->button() == Qt::LeftButton) {
        m_leftMousePressed = true;
        m_camera.dragging = true;
        m_camera.panning = false;
    } else if (event->button() == Qt::RightButton) {
        m_rightMousePressed = true;
        setGravityEnabled(true);
    }

    m_camera.update();
}

void BlackHoleWidget::mouseMoveEvent(QMouseEvent *event)
{
    QPoint delta = event->pos() - m_lastMousePos;

    if (m_leftMousePressed) {
        m_camera.azimuth += delta.x() * m_camera.orbitSpeed;
        m_camera.elevation -= delta.y() * m_camera.orbitSpeed;
        m_camera.elevation = qBound(0.01f, m_camera.elevation, float(M_PI) - 0.01f);

        m_camera.update();
        emit cameraPositionChanged(m_camera.position());
    }

    m_lastMousePos = event->pos();
    update();
}

void BlackHoleWidget::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        m_leftMousePressed = false;
        m_camera.dragging = false;
    } else if (event->button() == Qt::RightButton) {
        m_rightMousePressed = false;
        setGravityEnabled(false);
    }

    m_camera.update();
}

void BlackHoleWidget::wheelEvent(QWheelEvent *event)
{
    float delta = event->angleDelta().y() / 120.0f;
    m_camera.radius -= delta * m_camera.zoomSpeed;
    m_camera.radius = qBound(m_camera.minRadius, m_camera.radius, m_camera.maxRadius);

    m_camera.update();
    emit cameraPositionChanged(m_camera.position());
    update();
}

void BlackHoleWidget::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_G:
        setGravityEnabled(!m_gravityEnabled);
        break;
    case Qt::Key_R:
        resetCamera();
        break;
    default:
        QOpenGLWidget::keyPressEvent(event);
    }
}

void BlackHoleWidget::keyReleaseEvent(QKeyEvent *event)
{
    QOpenGLWidget::keyReleaseEvent(event);
}

// Public interface
void BlackHoleWidget::setGravityEnabled(bool enabled)
{
    bool wasEnabled = m_gravityEnabled;
    m_gravityEnabled = enabled;

    // Force immediate visual update when gravity state changes
    if (wasEnabled != enabled) {
        if (m_texture) {
            delete m_texture;
            m_texture = nullptr;
        }
        update(); // Force redraw
    }
}

void BlackHoleWidget::resetCamera()
{
    m_camera.radius = 6.34194e10f;
    m_camera.azimuth = 0.0f;
    m_camera.elevation = M_PI / 2.0f;
    m_camera.update();
    emit cameraPositionChanged(m_camera.position());
    update();
}

void BlackHoleWidget::setComputeResolution(int width, int height)
{
    m_computeWidth = qBound(100, width, 1920);
    m_computeHeight = qBound(100, height, 1080);
    update();
}

void BlackHoleWidget::animate()
{
    update();
}

void BlackHoleWidget::updateFPS()
{
    m_currentFPS = m_frameCount;
    m_frameCount = 0;
}

// createBlackHoleTexture metodunu gravity-aware hale getirin:

void BlackHoleWidget::createBlackHoleTexture()
{
    try {
        if (m_computeWidth <= 0 || m_computeHeight <= 0) {
            qWarning() << "Invalid texture dimensions!";
            return;
        }

        QImage blackHoleImage(m_computeWidth, m_computeHeight, QImage::Format_RGBA8888);

        float cameraDistance = qBound(0.1f, float(m_camera.radius / 1e11f), 100.0f);
        float zoom = qBound(0.1f, 10.0f / cameraDistance, 10.0f);

        float orbitSpeedFactor = m_camera.orbitSpeed * 100.0f;
        static float rotationTime = 0.0f;

        // GRAVITY EFFECT: Only rotate when gravity is enabled
        if (m_gravityEnabled) {
            rotationTime += orbitSpeedFactor * 0.1f;
        }
        // When gravity is disabled, rotation gradually slows down
        else {
            rotationTime += orbitSpeedFactor * 0.01f; // Much slower rotation
        }

        for (int y = 0; y < m_computeHeight; ++y) {
            for (int x = 0; x < m_computeWidth; ++x) {
                float u = float(x) / float(m_computeWidth - 1);
                float v = float(y) / float(m_computeHeight - 1);

                float centerX = 0.5f;
                float centerY = 0.5f;
                float scaledU = centerX + (u - centerX) * zoom;
                float scaledV = centerY + (v - centerY) * zoom;

                // Apply rotation based on orbit speed AND gravity state
                float effectiveRotation = m_gravityEnabled ? rotationTime : rotationTime * 0.1f;
                float cosRot = qCos(effectiveRotation);
                float sinRot = qSin(effectiveRotation);
                float rotatedU = centerX + (scaledU - centerX) * cosRot - (scaledV - centerY) * sinRot;
                float rotatedV = centerY + (scaledU - centerX) * sinRot + (scaledV - centerY) * cosRot;

                float dist = qSqrt((rotatedU - centerX) * (rotatedU - centerX) + (rotatedV - centerY) * (rotatedV - centerY));

                QColor color;

                float blackHoleSize = qBound(0.01f, 0.06f * zoom, 0.5f);
                float innerDiskSize = qBound(0.02f, 0.15f * zoom, 0.7f);
                float outerDiskSize = qBound(0.05f, 0.35f * zoom, 1.0f);

                if (dist < blackHoleSize) {
                    color = QColor(0, 0, 0, 255);
                }
                else if (dist < innerDiskSize) {
                    float intensity = qBound(0.0f, (innerDiskSize - dist) / qMax(0.01f, innerDiskSize - blackHoleSize), 1.0f);

                    // GRAVITY EFFECT: Different spiral patterns based on gravity state
                    float angle = qAtan2(rotatedV - centerY, rotatedU - centerX);

                    if (m_gravityEnabled) {
                        // Active gravity: Strong spiral and flickering
                        float spiral = 1.0f + 0.5f * qSin(angle * 4.0f + effectiveRotation * orbitSpeedFactor);
                        float flicker = 0.8f + 0.2f * qSin(effectiveRotation * 3.0f + dist * 20.0f);
                        intensity *= qBound(0.3f, spiral * flicker, 2.0f);
                    } else {
                        // No gravity: Stable, dim disk
                        float spiral = 1.0f + 0.1f * qSin(angle * 2.0f + effectiveRotation);
                        intensity *= qBound(0.7f, spiral, 1.1f);
                        intensity *= 0.6f; // Dimmer when gravity is off
                    }

                    color = QColor(qMin(255, int(255 * intensity)),
                                   qMin(255, int(200 * intensity)),
                                   qMin(100, int(50 * intensity)), 255);
                }
                else if (dist < outerDiskSize) {
                    float intensity = qBound(0.0f, (outerDiskSize - dist) / qMax(0.01f, outerDiskSize - innerDiskSize), 1.0f);

                    // GRAVITY EFFECT: Outer disk behavior
                    float angle = qAtan2(rotatedV - centerY, rotatedU - centerX);

                    if (m_gravityEnabled) {
                        // Active gravity: Dynamic outer disk
                        float outerSpiral = 1.0f + 0.6f * qSin(angle * 3.0f + effectiveRotation * orbitSpeedFactor * 0.7f);
                        intensity *= qBound(0.2f, outerSpiral, 1.8f);
                    } else {
                        // No gravity: Static outer disk
                        float outerSpiral = 1.0f + 0.2f * qSin(angle * 1.5f);
                        intensity *= qBound(0.5f, outerSpiral, 1.0f);
                        intensity *= 0.4f; // Much dimmer when gravity is off
                    }

                    color = QColor(qMin(255, int(255 * intensity)),
                                   qMin(150, int(100 * intensity)), 0, 255);
                }
                else {
                    // GRAVITY EFFECT: Background and stars
                    if (m_gravityEnabled) {
                        color = QColor(1, 1, 12, 255); // Slightly brighter space when gravity active
                    } else {
                        color = QColor(1, 1, 6, 255); // Darker space when gravity off
                    }

                    // Rotating star field based on orbit speed and gravity
                    int adjustedX = x + int(effectiveRotation * orbitSpeedFactor * 0.1f);
                    int adjustedY = y + int(effectiveRotation * orbitSpeedFactor * 0.05f);

                    if ((adjustedX % 31 == 7 && adjustedY % 23 == 11) ||
                        (adjustedX % 41 == 19 && adjustedY % 37 == 5)) {

                        if (m_gravityEnabled) {
                            // Twinkling stars when gravity is active
                            float twinkle = 0.6f + 0.4f * qSin(effectiveRotation * orbitSpeedFactor + adjustedX * 0.1f);
                            color = QColor(int(255 * twinkle), int(255 * twinkle), 255, 255);
                        } else {
                            // Static dim stars when gravity is off
                            color = QColor(150, 150, 200, 255);
                        }
                    }
                }

                blackHoleImage.setPixelColor(x, y, color);
            }
        }

        m_texture = new QOpenGLTexture(blackHoleImage);
        m_texture->setMinificationFilter(QOpenGLTexture::Linear);
        m_texture->setMagnificationFilter(QOpenGLTexture::Linear);
        m_texture->setWrapMode(QOpenGLTexture::ClampToEdge);

    } catch (...) {
        qWarning() << "Exception in createBlackHoleTexture!";
        if (m_texture) {
            delete m_texture;
            m_texture = nullptr;
        }
    }
}

void BlackHoleWidget::setZoom(int value)
{
    float factor = float(value) / 50.0f;
    float newRadius = 6.34194e10f / factor;
    m_camera.radius = qBound(m_camera.minRadius, newRadius, m_camera.maxRadius);
    m_camera.update();

    emit cameraPositionChanged(m_camera.position());
    update();
}

void BlackHoleWidget::setOrbitSpeed(int value)
{
    m_camera.orbitSpeed = float(value) / 2500.0f;
    m_camera.update();
    update();
}

void BlackHoleWidget::paintGL()
{
    glClearColor(0.01f, 0.01f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glViewport(0, 0, m_windowWidth, m_windowHeight);

    double deltaTime = m_lastTime.restart() / 1000.0;
    updatePhysics(deltaTime);

    static QVector3D lastCameraPos = m_camera.position();
    static float lastRadius = m_camera.radius;
    static float lastOrbitSpeed = m_camera.orbitSpeed;
    static bool lastGravityState = m_gravityEnabled; // ADD THIS LINE
    static int framesSinceLastUpdate = 0;

    framesSinceLastUpdate++;

    bool significantCameraChange = (m_camera.position() - lastCameraPos).length() > 1e10f ||
                                   qAbs(m_camera.radius - lastRadius) > 1e10f;

    bool orbitSpeedChanged = qAbs(m_camera.orbitSpeed - lastOrbitSpeed) > 0.0001f;
    bool gravityChanged = (m_gravityEnabled != lastGravityState); // ADD THIS LINE

    // Update intervals based on gravity state
    int updateInterval = 30;
    if (m_gravityEnabled) {
        // More frequent updates when gravity is active
        if (m_camera.orbitSpeed > 0.01f) {
            updateInterval = 10;
        }
        if (m_camera.orbitSpeed > 0.02f) {
            updateInterval = 5;
        }
    } else {
        // Less frequent updates when gravity is off
        updateInterval = 60;
    }

    bool shouldUpdateTexture = !m_texture ||
                               (significantCameraChange && framesSinceLastUpdate > updateInterval) ||
                               orbitSpeedChanged ||
                               gravityChanged || // ADD THIS LINE
                               (m_gravityEnabled && m_camera.orbitSpeed > 0.005f && framesSinceLastUpdate > updateInterval);

    if (shouldUpdateTexture) {
        try {
            if (m_texture) {
                m_texture->release();
                delete m_texture;
                m_texture = nullptr;
            }

            createBlackHoleTexture();
            lastCameraPos = m_camera.position();
            lastRadius = m_camera.radius;
            lastOrbitSpeed = m_camera.orbitSpeed;
            lastGravityState = m_gravityEnabled; // ADD THIS LINE
            framesSinceLastUpdate = 0;

        } catch (...) {
            qWarning() << "ERROR: Texture creation failed!";
            return;
        }
    }

    // Safe rendering
    if (m_shaderProgram && m_texture && m_texture->isCreated()) {
        try {
            m_shaderProgram->bind();

            glActiveTexture(GL_TEXTURE0);
            m_texture->bind();
            m_shaderProgram->setUniformValue("screenTexture", 0);

            glDisable(GL_DEPTH_TEST);

            if (m_quadVAO.isCreated()) {
                m_quadVAO.bind();
                glDrawArrays(GL_TRIANGLES, 0, 6);
                m_quadVAO.release();
            }

            glEnable(GL_DEPTH_TEST);
            m_texture->release();
            m_shaderProgram->release();
        } catch (...) {
            qWarning() << "ERROR: Rendering failed!";
        }
    }

    m_frameCount++;
}
