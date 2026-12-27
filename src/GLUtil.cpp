#include "GLUtil.h"
#include "ViewCtx.h"
#include "Util.h"

#include <QDebug>
#include <QFont>
#include <QHash>
#include <QImage>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QPainter>
#include <QPainterPath>
#include <QPair>
#include <QPen>
#include <QRegularExpression>
#include <QSettings>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

const int CircleSegments = 48;

struct Shapes
{
    QOpenGLVertexArrayObject quadVao;
    QOpenGLBuffer quadVbo;
    QOpenGLVertexArrayObject circleVao;
    QOpenGLBuffer circleVbo;
    QOpenGLShaderProgram flatShader;
    QOpenGLContext *context = nullptr;
};

Shapes&
shapes()
{
    static Shapes *sPtr = new Shapes();
    Shapes &s = *sPtr;
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    if (s.context == ctx)
        return s;
    s.context = ctx;
    QOpenGLFunctions_4_1_Core *f = GLUtil::gl();

    const GLfloat quad[] = {
        0.f, 1.f,  0.f, 0.f,
        0.f, 0.f,  0.f, 1.f,
        1.f, 1.f,  1.f, 0.f,
        1.f, 0.f,  1.f, 1.f,
    };
    s.quadVao.destroy();
    s.quadVao.create();
    s.quadVao.bind();
    s.quadVbo.destroy();
    s.quadVbo.create();
    s.quadVbo.bind();
    s.quadVbo.allocate(quad, sizeof(quad));
    f->glEnableVertexAttribArray(0);
    f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4*sizeof(GLfloat),
                             nullptr);
    f->glEnableVertexAttribArray(1);
    f->glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4*sizeof(GLfloat),
                             reinterpret_cast<void*>(2*sizeof(GLfloat)));
    s.quadVao.release();

    std::vector<GLfloat> circle;
    circle.push_back(0.f);
    circle.push_back(0.f);
    for (int i = 0; i <= CircleSegments; i++) {
        double a = 2. * M_PI * i / CircleSegments;
        circle.push_back(GLfloat(std::cos(a)));
        circle.push_back(GLfloat(std::sin(a)));
    }
    s.circleVao.destroy();
    s.circleVao.create();
    s.circleVao.bind();
    s.circleVbo.destroy();
    s.circleVbo.create();
    s.circleVbo.bind();
    s.circleVbo.allocate(circle.data(), int(circle.size() * sizeof(GLfloat)));
    f->glEnableVertexAttribArray(0);
    f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    s.circleVao.release();

    s.flatShader.removeAllShaders();
    Util::loadGLSLShader(QOpenGLShader::Vertex, ":flat.vert", &s.flatShader);
    Util::loadGLSLShader(QOpenGLShader::Fragment, ":flat.frag", &s.flatShader);
    if (!s.flatShader.link())
        qWarning() << "Failed to link flat shader program";
    return s;
}

QOpenGLTexture* createUnionFlowBikeTexture()
{
    QImage img(128, 128, QImage::Format_RGBA8888);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Rear and front wheels (facing right)
    auto drawWheel = [&](QPointF c, qreal r) {
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor("#0F172A"), 7.0, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(c, r, r);
        p.setPen(QPen(QColor("#E2E8F0"), 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawEllipse(c, r - 2.2, r - 2.2);
        p.setPen(QPen(QColor("#CBD5E1"), 1.2));
        for (int i = 0; i < 6; ++i) {
            double a = i * M_PI / 6.0;
            p.drawLine(QPointF(c.x() + (r - 3) * std::cos(a), c.y() + (r - 3) * std::sin(a)),
                       QPointF(c.x() - (r - 3) * std::cos(a), c.y() - (r - 3) * std::sin(a)));
        }
        p.setBrush(QColor("#94A3B8"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(c, 3.0, 3.0);
    };

    const QPointF rearHub(29.0, 93.0);
    const QPointF frontHub(99.0, 93.0);
    drawWheel(rearHub, 21.0);
    drawWheel(frontHub, 21.0);

    // Rear rack & orange pannier (signature Union Flow accessory)
    p.setPen(QPen(QColor("#CBD5E1"), 2.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(18.0, 62.0), QPointF(44.0, 62.0));
    p.drawLine(QPointF(44.0, 62.0), rearHub);

    p.setBrush(QColor("#EA580C"));
    p.setPen(QPen(QColor("#7C2D12"), 2.0));
    p.drawRoundedRect(QRectF(12.0, 63.0, 24.0, 24.0), 4.0, 4.0);
    p.setBrush(QColor("#FB923C"));
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(13.5, 64.5, 21.0, 7.0), 2.5, 2.5);
    // Reflective strip on pannier
    p.setBrush(QColor("#F8FAFC"));
    p.drawRect(QRectF(15.0, 78.0, 3.5, 6.0));

    // Cobalt-blue step-through Dutch frame (with subtle light rim so it reads on dark maps)
    const QPointF bb(54.0, 91.0);
    const QPointF seatTop(42.0, 47.0);
    const QPointF headTop(86.0, 46.0);
    const QPointF headBot(89.0, 58.0);

    auto drawTube = [&](const QPointF &a, const QPointF &b, qreal w) {
        p.setPen(QPen(QColor("#93C5FD"), w + 2.2, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
        p.setPen(QPen(QColor("#1D4ED8"), w, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(a, b);
    };

    // Rear triangle + seat tube + front fork
    drawTube(rearHub, bb, 4.0);
    drawTube(rearHub, QPointF(45.5, 58.0), 3.6);
    drawTube(bb, seatTop, 5.2);
    drawTube(headTop, frontHub, 4.8);

    // Step-through double curved downtubes
    QPainterPath lowTube;
    lowTube.moveTo(headBot);
    lowTube.quadTo(QPointF(71.0, 88.0), bb);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#93C5FD"), 6.6, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(lowTube);
    p.setPen(QPen(QColor("#1D4ED8"), 4.6, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(lowTube);

    QPainterPath midTube;
    midTube.moveTo(headTop);
    midTube.quadTo(QPointF(66.0, 72.0), QPointF(48.0, 72.0));
    p.setPen(QPen(QColor("#93C5FD"), 5.8, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(midTube);
    p.setPen(QPen(QColor("#2563EB"), 3.8, Qt::SolidLine, Qt::RoundCap));
    p.drawPath(midTube);

    // Black enclosed Dutch chaincase
    p.setBrush(QColor("#111827"));
    p.setPen(QPen(QColor("#94A3B8"), 1.5));
    QPainterPath chaincase;
    chaincase.moveTo(27.0, 89.0);
    chaincase.lineTo(54.0, 85.0);
    chaincase.arcTo(QRectF(48.0, 85.0, 12.0, 12.0), 90, -180);
    chaincase.lineTo(27.0, 96.0);
    chaincase.arcTo(QRectF(24.0, 89.0, 6.0, 7.0), -90, -180);
    p.drawPath(chaincase);

    // Silver front porteur rack
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor("#E2E8F0"), 2.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(QPointF(88.0, 56.0), QPointF(112.0, 56.0));
    p.drawLine(QPointF(112.0, 56.0), QPointF(114.0, 49.0));
    p.drawLine(QPointF(107.0, 56.0), frontHub);

    // Upright swept-back handlebars
    p.setPen(QPen(QColor("#E2E8F0"), 3.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawLine(headTop, QPointF(84.0, 32.0));
    p.drawLine(QPointF(84.0, 32.0), QPointF(71.0, 34.0));
    p.setPen(QPen(QColor("#1E293B"), 4.2, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(75.0, 33.4), QPointF(68.0, 34.5));

    // Wide black saddle
    p.setBrush(QColor("#111827"));
    p.setPen(QPen(QColor("#CBD5E1"), 1.6));
    p.drawRoundedRect(QRectF(33.0, 41.0, 18.0, 7.0), 3.5, 3.5);

    p.end();

    QOpenGLTexture *tex = new QOpenGLTexture(img, QOpenGLTexture::DontGenerateMipMaps);
    tex->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
    tex->setWrapMode(QOpenGLTexture::ClampToEdge);
    return tex;
}

QOpenGLTexture* createWalkerTexture()
{
    QImage img(128, 128, QImage::Format_RGBA8888);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);

    // Draw in crisp white with dark outline so shader can tint body cleanly
    auto strokeAndFill = [&](const QPainterPath &path) {
        p.setPen(QPen(QColor("#0F172A"), 5.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.setPen(QPen(QColor("#FFFFFF"), 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(QColor("#FFFFFF"));
        p.drawPath(path);
    };

    // Head
    p.setPen(QPen(QColor("#0F172A"), 4.0));
    p.setBrush(QColor("#FFFFFF"));
    p.drawEllipse(QPointF(66.0, 22.0), 11.0, 11.0);

    // Torso & striding limbs (facing right)
    QPainterPath body;
    // Torso
    body.moveTo(64.0, 35.0);
    body.lineTo(59.0, 68.0);
    // Front leg
    body.moveTo(59.0, 68.0);
    body.lineTo(74.0, 89.0);
    body.lineTo(83.0, 110.0);
    // Back leg
    body.moveTo(59.0, 68.0);
    body.lineTo(44.0, 91.0);
    body.lineTo(35.0, 110.0);
    // Front arm
    body.moveTo(63.0, 42.0);
    body.lineTo(79.0, 58.0);
    body.lineTo(85.0, 72.0);
    // Back arm
    body.moveTo(63.0, 42.0);
    body.lineTo(47.0, 58.0);
    body.lineTo(42.0, 71.0);

    p.setPen(QPen(QColor("#0F172A"), 14.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(body);
    p.setPen(QPen(QColor("#FFFFFF"), 8.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPath(body);

    p.end();

    QOpenGLTexture *tex = new QOpenGLTexture(img, QOpenGLTexture::DontGenerateMipMaps);
    tex->setMinMagFilters(QOpenGLTexture::Linear, QOpenGLTexture::Linear);
    tex->setWrapMode(QOpenGLTexture::ClampToEdge);
    return tex;
}

}

QOpenGLFunctions_4_1_Core*
GLUtil::gl()
{
    static QOpenGLFunctions_4_1_Core funcs;
    static QOpenGLContext *funcsContext = nullptr;
    QOpenGLContext *ctx = QOpenGLContext::currentContext();
    if (ctx != funcsContext) {
        funcs.initializeOpenGLFunctions();
        funcsContext = ctx;
    }
    return &funcs;
}

void
GLUtil::drawUnitQuad()
{
    Shapes &s = shapes();
    s.quadVao.bind();
    gl()->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    s.quadVao.release();
}

void
GLUtil::drawCircle(const QMatrix4x4 &mvp, const QVector4D &color,
                   float radius, bool filled)
{
    Shapes &s = shapes();
    QMatrix4x4 scaled = mvp;
    scaled.scale(radius, radius, 1.0f);
    s.flatShader.bind();
    s.flatShader.setUniformValue("mvp", scaled);
    s.flatShader.setUniformValue("uColor", color);
    s.circleVao.bind();
    if (filled)
        gl()->glDrawArrays(GL_TRIANGLE_FAN, 0, CircleSegments + 2);
    else
        gl()->glDrawArrays(GL_LINE_STRIP, 1, CircleSegments + 1);
    s.circleVao.release();
    s.flatShader.release();
}

namespace {
    struct CircleInstanceData {
        float x, y, radius, dirX;
        float r, g, b, a;
    };

    bool s_markerLoaded = false;
    GLUtil::MarkerType s_markerType = GLUtil::MarkerType::ClassicDot;
    float s_markerSizeScale = 1.0f;

    void ensureMarkerSettingsLoaded()
    {
        if (s_markerLoaded)
            return;
        s_markerLoaded = true;
        QSettings qs;
        s_markerType = static_cast<GLUtil::MarkerType>(
            qs.value("markers/type", int(GLUtil::MarkerType::ClassicDot)).toInt());
        s_markerSizeScale = qBound(0.2f, qs.value("markers/sizeScale", 1.0f).toFloat(), 5.0f);
    }

    bool s_inCircleBatch = false;
    MapPoint s_batchW2C(0., 0.);
    QMatrix4x4 s_batchProj;
    std::vector<CircleInstanceData> s_circleInstances;
    QOpenGLShaderProgram *s_instCircleShader = nullptr;
    QOpenGLVertexArrayObject *s_instCircleVao = nullptr;
    QOpenGLBuffer *s_instCircleQuadVbo = nullptr;
    QOpenGLBuffer *s_instCircleDataVbo = nullptr;
    QOpenGLTexture *s_bikeTex = nullptr;
    QOpenGLTexture *s_walkerTex = nullptr;

    bool s_waypointSettingsLoaded = false;
    GLUtil::WaypointMarkerType s_waypointType = GLUtil::WaypointMarkerType::FromGpxFile;
    float s_waypointSizeScale = 1.0f;
    bool s_waypointSyncToPlayback = true;
    bool s_waypointFadeWithComet = false;
    bool s_waypointShowRing = true;
    bool s_waypointShowUnmatched = false;

    bool s_inWaypointBatch = false;
    MapPoint s_wptBatchW2C(0., 0.);
    QMatrix4x4 s_wptBatchProj;
    std::vector<CircleInstanceData> s_waypointInstances;
    QHash<QString, std::vector<CircleInstanceData>> s_waypointBuckets;
    QHash<QString, QOpenGLTexture*> *s_emojiTexCache = nullptr;

    void ensureWaypointSettingsLoaded()
    {
        if (s_waypointSettingsLoaded)
            return;
        s_waypointSettingsLoaded = true;
        QSettings qs;
        int rawType = qs.value("waypoints/typeV2",
                               int(GLUtil::WaypointMarkerType::FromGpxFile)).toInt();
        if (rawType < int(GLUtil::WaypointMarkerType::FromGpxFile) ||
            rawType > int(GLUtil::WaypointMarkerType::None))
        {
            rawType = int(GLUtil::WaypointMarkerType::FromGpxFile);
        }
        s_waypointType = static_cast<GLUtil::WaypointMarkerType>(rawType);
        s_waypointSizeScale = qBound(0.2f, qs.value("waypoints/sizeScale", 1.0f).toFloat(), 5.0f);
        s_waypointSyncToPlayback = qs.value("waypoints/syncToPlayback", true).toBool();
        s_waypointFadeWithComet = qs.value("waypoints/fadeWithComet", false).toBool();
        s_waypointShowRing = qs.value("waypoints/showRing", true).toBool();
        s_waypointShowUnmatched = qs.value("waypoints/showUnmatched", false).toBool();
    }

    void drawFallbackWaypointVector(QPainter &p, GLUtil::WaypointMarkerType type)
    {
        p.setRenderHint(QPainter::Antialiasing, true);
        switch (type) {
        case GLUtil::WaypointMarkerType::Bouquet: {
            // Simple floral cluster fallback
            p.setPen(QPen(QColor("#15803D"), 7.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(64, 68), QPointF(64, 108));
            p.drawLine(QPointF(50, 62), QPointF(64, 96));
            p.drawLine(QPointF(78, 62), QPointF(64, 96));
            const QPointF petals[] = { {44, 44}, {84, 44}, {64, 32}, {52, 60}, {76, 60} };
            const QColor cols[] = { QColor("#F43F5E"), QColor("#EC4899"), QColor("#FACC15"),
                                    QColor("#A855F7"), QColor("#FB923C") };
            for (int i = 0; i < 5; ++i) {
                p.setPen(QPen(QColor("#0F172A"), 3.0));
                p.setBrush(cols[i]);
                p.drawEllipse(petals[i], 14.0, 14.0);
            }
            break;
        }
        case GLUtil::WaypointMarkerType::Footprints: {
            p.setPen(QPen(QColor("#F8FAFC"), 3.5));
            p.setBrush(QColor("#334155"));
            p.drawEllipse(QPointF(44, 52), 14.0, 22.0);
            p.drawEllipse(QPointF(46, 86), 11.0, 12.0);
            p.drawEllipse(QPointF(84, 66), 14.0, 22.0);
            p.drawEllipse(QPointF(82, 100), 11.0, 12.0);
            break;
        }
        case GLUtil::WaypointMarkerType::Seedling: {
            p.setPen(QPen(QColor("#15803D"), 7.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(64, 106), QPointF(64, 54));
            p.setPen(QPen(QColor("#0F172A"), 3.0));
            p.setBrush(QColor("#4ADE80"));
            QPainterPath leftLeaf;
            leftLeaf.moveTo(64, 66);
            leftLeaf.quadTo(26, 56, 26, 28);
            leftLeaf.quadTo(56, 32, 64, 66);
            p.drawPath(leftLeaf);
            QPainterPath rightLeaf;
            rightLeaf.moveTo(64, 60);
            rightLeaf.quadTo(102, 48, 102, 22);
            rightLeaf.quadTo(72, 26, 64, 60);
            p.drawPath(rightLeaf);
            break;
        }
        case GLUtil::WaypointMarkerType::Pin: {
            p.setPen(QPen(QColor("#0F172A"), 3.5));
            p.setBrush(QColor("#EF4444"));
            p.drawEllipse(QPointF(64, 42), 24.0, 24.0);
            p.setPen(QPen(QColor("#E2E8F0"), 7.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(64, 66), QPointF(64, 110));
            break;
        }
        case GLUtil::WaypointMarkerType::Star: {
            QPainterPath star;
            for (int i = 0; i < 10; ++i) {
                double a = -M_PI * 0.5 + i * M_PI / 5.0;
                double r = (i % 2 == 0) ? 44.0 : 20.0;
                QPointF pt(64.0 + r * std::cos(a), 64.0 + r * std::sin(a));
                if (i == 0) star.moveTo(pt); else star.lineTo(pt);
            }
            star.closeSubpath();
            p.setPen(QPen(QColor("#78350F"), 3.5));
            p.setBrush(QColor("#FACC15"));
            p.drawPath(star);
            break;
        }
        case GLUtil::WaypointMarkerType::Camera: {
            p.setPen(QPen(QColor("#F8FAFC"), 3.5));
            p.setBrush(QColor("#334155"));
            p.drawRoundedRect(QRectF(22, 40, 84, 58), 10, 10);
            p.setBrush(QColor("#38BDF8"));
            p.drawEllipse(QPointF(64, 69), 18.0, 18.0);
            break;
        }
        case GLUtil::WaypointMarkerType::Butterfly:
        default: {
            p.setPen(QPen(QColor("#0F172A"), 3.0));
            p.setBrush(QColor("#38BDF8"));
            p.drawEllipse(QPointF(42, 48), 22.0, 18.0);
            p.drawEllipse(QPointF(86, 48), 22.0, 18.0);
            p.setBrush(QColor("#818CF8"));
            p.drawEllipse(QPointF(46, 78), 16.0, 15.0);
            p.drawEllipse(QPointF(82, 78), 16.0, 15.0);
            p.setPen(QPen(QColor("#0F172A"), 7.0, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(QPointF(64, 34), QPointF(64, 92));
            break;
        }
        }
    }

    QString presetEmojiForType(GLUtil::WaypointMarkerType type)
    {
        switch (type) {
        case GLUtil::WaypointMarkerType::Seedling:   return QString::fromUtf8("\xF0\x9F\x8C\xB1"); // 🌱
        case GLUtil::WaypointMarkerType::Bouquet:    return QString::fromUtf8("\xF0\x9F\x92\x90"); // 💐
        case GLUtil::WaypointMarkerType::Footprints: return QString::fromUtf8("\xF0\x9F\x91\xA3"); // 👣
        case GLUtil::WaypointMarkerType::Butterfly:  return QString::fromUtf8("\xF0\x9F\xA6\x8B"); // 🦋
        case GLUtil::WaypointMarkerType::Camera:     return QString::fromUtf8("\xF0\x9F\x93\xB7"); // 📷
        case GLUtil::WaypointMarkerType::Pin:        return QString::fromUtf8("\xF0\x9F\x93\x8D"); // 📍
        case GLUtil::WaypointMarkerType::Star:       return QString::fromUtf8("\xE2\xAD\x90");     // ⭐
        default:                                     return QString::fromUtf8("\xF0\x9F\x8C\xB1"); // 🌱
        }
    }

    QOpenGLTexture* createWaypointEmojiTexture(const QString &emoji,
                                               GLUtil::WaypointMarkerType fallbackType)
    {
        // Render colour emoji natively via Apple Color Emoji into ARGB32_Premultiplied
        QImage canvas(192, 192, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(Qt::transparent);
        {
            QPainter p(&canvas);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setRenderHint(QPainter::TextAntialiasing, true);
            QFont f(QStringLiteral("Apple Color Emoji"));
            f.setPixelSize(112);
            p.setFont(f);
            p.setPen(Qt::white);
            p.drawText(QRect(0, 0, 192, 192), Qt::AlignCenter, emoji);
        }

        int minX = canvas.width(), maxX = -1;
        int minY = canvas.height(), maxY = -1;
        for (int y = 0; y < canvas.height(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb*>(canvas.constScanLine(y));
            for (int x = 0; x < canvas.width(); ++x) {
                if (qAlpha(line[x]) > 10) {
                    minX = std::min(minX, x);
                    maxX = std::max(maxX, x);
                    minY = std::min(minY, y);
                    maxY = std::max(maxY, y);
                }
            }
        }

        QImage finalImg(128, 128, QImage::Format_ARGB32_Premultiplied);
        finalImg.fill(Qt::transparent);

        if (minX <= maxX && minY <= maxY) {
            QImage cropped = canvas.copy(minX, minY, maxX - minX + 1, maxY - minY + 1);
            QImage scaled = cropped.scaled(112, 112, Qt::KeepAspectRatio, Qt::SmoothTransformation);
            int drawX = (128 - scaled.width()) / 2;
            int drawY = (128 - scaled.height()) / 2;

            QPainter fp(&finalImg);
            fp.setRenderHint(QPainter::SmoothPixmapTransform, true);
            fp.drawImage(drawX, drawY, scaled);
            fp.end();
        } else {
            QPainter fp(&finalImg);
            drawFallbackWaypointVector(fp, fallbackType);
            fp.end();
        }

        QImage rgba = finalImg.convertToFormat(QImage::Format_RGBA8888);
        QOpenGLTexture *tex = new QOpenGLTexture(rgba, QOpenGLTexture::GenerateMipMaps);
        tex->setMinMagFilters(QOpenGLTexture::LinearMipMapLinear, QOpenGLTexture::Linear);
        tex->setWrapMode(QOpenGLTexture::ClampToEdge);
        return tex;
    }

    QOpenGLTexture* getEmojiTexture(const QString &emoji,
                                    GLUtil::WaypointMarkerType fallbackType)
    {
        QString key = emoji.isEmpty() ? presetEmojiForType(fallbackType) : emoji;
        if (!s_emojiTexCache)
            s_emojiTexCache = new QHash<QString, QOpenGLTexture*>();
        auto it = s_emojiTexCache->constFind(key);
        if (it != s_emojiTexCache->constEnd())
            return it.value();
        QOpenGLTexture *tex = createWaypointEmojiTexture(key, fallbackType);
        s_emojiTexCache->insert(key, tex);
        return tex;
    }

    void ensureInstancedCirclePipeline()
    {
        if (s_instCircleShader)
            return;

        QOpenGLFunctions_4_1_Core *f = GLUtil::gl();
        static const char *vertSrc =
            "#version 410 core\n"
            "layout(location = 0) in vec2 aQuad;\n"
            "layout(location = 1) in vec4 aPosRadius;\n"
            "layout(location = 2) in vec4 aColor;\n"
            "uniform mat4 uProj;\n"
            "uniform float uSizeScale;\n"
            "out vec2 vLocal;\n"
            "out vec4 vColor;\n"
            "out float vDirX;\n"
            "void main() {\n"
            "    vec2 pos = aPosRadius.xy + aQuad * (aPosRadius.z * uSizeScale);\n"
            "    gl_Position = uProj * vec4(pos, 0.0, 1.0);\n"
            "    vLocal = aQuad;\n"
            "    vColor = aColor;\n"
            "    vDirX = aPosRadius.w;\n"
            "}\n";
        static const char *fragSrc =
            "#version 410 core\n"
            "uniform int uMarkerType;\n"
            "uniform sampler2D uSpriteTex;\n"
            "in vec2 vLocal;\n"
            "in vec4 vColor;\n"
            "in float vDirX;\n"
            "out vec4 fragColor;\n"
            "void main() {\n"
            "    if (uMarkerType == 1) {\n"
            "        // Soft glowing spark\n"
            "        float d = length(vLocal);\n"
            "        if (d > 1.0) discard;\n"
            "        float core = exp(-d * d * 7.0);\n"
            "        float halo = pow(max(0.0, 1.0 - d), 2.2) * 0.85;\n"
            "        vec3 rgb = mix(vColor.rgb, vec3(1.0), core * 0.85);\n"
            "        fragColor = vec4(rgb, vColor.a * clamp(core + halo, 0.0, 1.0));\n"
            "    } else if (uMarkerType == 2) {\n"
            "        // Diamond\n"
            "        float d = abs(vLocal.x) + abs(vLocal.y);\n"
            "        if (d > 1.0) discard;\n"
            "        float rim = smoothstep(0.68, 0.85, d);\n"
            "        vec3 rgb = mix(vColor.rgb, vec3(0.15, 0.15, 0.15), rim * 0.85);\n"
            "        float alpha = vColor.a * (1.0 - smoothstep(0.88, 1.0, d));\n"
            "        fragColor = vec4(rgb, alpha);\n"
            "    } else if (uMarkerType == 3 || uMarkerType == 4) {\n"
            "        // Sprite avatar (Union Flow Bike, Walker, or Waypoint Emoji)\n"
            "        float u = 0.5 + 0.5 * vLocal.x;\n"
            "        if (vDirX < 0.0) u = 1.0 - u;\n"
            "        float v = 0.5 - 0.5 * vLocal.y;\n"
            "        vec4 tex = texture(uSpriteTex, vec2(u, v));\n"
            "        if (tex.a < 0.02) discard;\n"
            "        if (uMarkerType == 4) {\n"
            "            // Tint walker while keeping dark outline\n"
            "            float lum = dot(tex.rgb, vec3(0.3, 0.59, 0.11));\n"
            "            vec3 tinted = mix(tex.rgb, vColor.rgb, smoothstep(0.35, 0.85, lum));\n"
            "            fragColor = vec4(tinted, tex.a * vColor.a);\n"
            "        } else {\n"
            "            fragColor = vec4(tex.rgb, tex.a * vColor.a);\n"
            "        }\n"
            "    } else if (uMarkerType == 5) {\n"
            "        // GaiaGPS-style white circular badge with bold coloured ring + centred emoji\n"
            "        float dist = length(vLocal);\n"
            "        if (dist > 1.0) discard;\n"
            "        float shadowDist = length(vLocal - vec2(0.0, -0.05));\n"
            "        float shadowAlpha = (1.0 - smoothstep(0.84, 1.0, shadowDist)) * 0.34;\n"
            "        float badgeMask = 1.0 - smoothstep(0.89, 0.93, dist);\n"
            "        if (badgeMask < 0.005) {\n"
            "            if (shadowAlpha < 0.01) discard;\n"
            "            fragColor = vec4(0.0, 0.0, 0.0, shadowAlpha * vColor.a);\n"
            "        } else {\n"
            "            float innerWhiteMask = 1.0 - smoothstep(0.62, 0.66, dist);\n"
            "            float outerWhiteMask = smoothstep(0.80, 0.84, dist);\n"
            "            float subtleEdge = smoothstep(0.87, 0.92, dist);\n"
            "            vec3 badgeRgb = mix(vColor.rgb, vec3(1.0), clamp(innerWhiteMask + outerWhiteMask, 0.0, 1.0));\n"
            "            badgeRgb = mix(badgeRgb, vec3(0.22, 0.25, 0.30), subtleEdge * 0.45);\n"
            "            vec2 eLocal = vLocal / 0.56;\n"
            "            if (abs(eLocal.x) <= 1.0 && abs(eLocal.y) <= 1.0) {\n"
            "                vec2 uv = vec2(0.5 + 0.5 * eLocal.x, 0.5 - 0.5 * eLocal.y);\n"
            "                vec4 tex = texture(uSpriteTex, uv);\n"
            "                badgeRgb = mix(badgeRgb, tex.rgb, tex.a);\n"
            "            }\n"
            "            vec3 finalRgb = mix(vec3(0.0), badgeRgb, badgeMask);\n"
            "            float finalAlpha = max(badgeMask, shadowAlpha) * vColor.a;\n"
            "            fragColor = vec4(finalRgb, finalAlpha);\n"
            "        }\n"
            "    } else {\n"
            "        // Classic Dot with crisp dark rim\n"
            "        float dist = length(vLocal);\n"
            "        if (dist > 1.0) discard;\n"
            "        float rim = smoothstep(0.68, 0.84, dist);\n"
            "        vec3 rgb = mix(vColor.rgb, vec3(0.15, 0.15, 0.15), rim * 0.85);\n"
            "        float alpha = vColor.a * (1.0 - smoothstep(0.88, 1.0, dist));\n"
            "        fragColor = vec4(rgb, alpha);\n"
            "    }\n"
            "}\n";

        s_instCircleShader = new QOpenGLShaderProgram();
        s_instCircleShader->addShaderFromSourceCode(QOpenGLShader::Vertex, vertSrc);
        s_instCircleShader->addShaderFromSourceCode(QOpenGLShader::Fragment, fragSrc);
        s_instCircleShader->link();

        static const float quadVerts[8] = {
            -1.f, -1.f,
             1.f, -1.f,
            -1.f,  1.f,
             1.f,  1.f
        };

        s_instCircleVao = new QOpenGLVertexArrayObject();
        s_instCircleVao->create();
        s_instCircleVao->bind();

        s_instCircleQuadVbo = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
        s_instCircleQuadVbo->create();
        s_instCircleQuadVbo->bind();
        s_instCircleQuadVbo->setUsagePattern(QOpenGLBuffer::StaticDraw);
        s_instCircleQuadVbo->allocate(quadVerts, sizeof(quadVerts));
        f->glEnableVertexAttribArray(0);
        f->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
        f->glVertexAttribDivisor(0, 0);

        s_instCircleDataVbo = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
        s_instCircleDataVbo->create();
        s_instCircleDataVbo->bind();
        s_instCircleDataVbo->setUsagePattern(QOpenGLBuffer::StreamDraw);
        f->glEnableVertexAttribArray(1);
        f->glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(CircleInstanceData), nullptr);
        f->glVertexAttribDivisor(1, 1);

        f->glEnableVertexAttribArray(2);
        f->glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(CircleInstanceData),
                                 reinterpret_cast<const void*>(4 * sizeof(float)));
        f->glVertexAttribDivisor(2, 1);

        s_instCircleVao->release();

        s_bikeTex = createUnionFlowBikeTexture();
        s_walkerTex = createWalkerTexture();
    }
}

void
GLUtil::setMarkerSettings(MarkerType type, float sizeScale)
{
    s_markerLoaded = true;
    s_markerType = type;
    s_markerSizeScale = qBound(0.2f, sizeScale, 5.0f);
}

GLUtil::MarkerType
GLUtil::markerType()
{
    ensureMarkerSettingsLoaded();
    return s_markerType;
}

float
GLUtil::markerSizeScale()
{
    ensureMarkerSettingsLoaded();
    return s_markerSizeScale;
}

void
GLUtil::beginCircleBatch(const ViewCtx &viewCtx)
{
    ensureMarkerSettingsLoaded();
    s_inCircleBatch = true;
    s_batchW2C = viewCtx.getWorldToCamera();
    s_batchProj = viewCtx.getProjection();
    s_circleInstances.clear();
}

bool
GLUtil::inCircleBatch()
{
    return s_inCircleBatch;
}

void
GLUtil::queueCircle(double worldX, double worldY, float radius,
                    const QVector4D &color, float dirX)
{
    if (!s_inCircleBatch || s_markerType == MarkerType::None)
        return;
    CircleInstanceData d;
    d.x = float(s_batchW2C.x + worldX);
    d.y = float(s_batchW2C.y + worldY);
    d.radius = radius;
    d.dirX = (dirX < 0.0f) ? -1.0f : 1.0f;
    d.r = color.x();
    d.g = color.y();
    d.b = color.z();
    d.a = color.w();
    s_circleInstances.push_back(d);
}

void
GLUtil::endCircleBatch()
{
    s_inCircleBatch = false;
    if (s_markerType == MarkerType::None || s_circleInstances.empty())
        return;

    ensureInstancedCirclePipeline();
    QOpenGLFunctions_4_1_Core *f = GLUtil::gl();

    float baseSpriteBoost = (s_markerType == MarkerType::UnionFlowBike ||
                             s_markerType == MarkerType::Walker) ? 2.8f : 1.0f;

    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (s_markerType == MarkerType::UnionFlowBike && s_bikeTex)
        s_bikeTex->bind(0);
    else if (s_markerType == MarkerType::Walker && s_walkerTex)
        s_walkerTex->bind(0);

    s_instCircleShader->bind();
    s_instCircleShader->setUniformValue("uProj", s_batchProj);
    s_instCircleShader->setUniformValue("uSizeScale", s_markerSizeScale * baseSpriteBoost);
    s_instCircleShader->setUniformValue("uMarkerType", int(s_markerType));
    s_instCircleShader->setUniformValue("uSpriteTex", 0);

    s_instCircleVao->bind();
    s_instCircleDataVbo->bind();
    s_instCircleDataVbo->allocate(
        s_circleInstances.data(),
        int(s_circleInstances.size() * sizeof(CircleInstanceData)));
    f->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4,
                             GLsizei(s_circleInstances.size()));
    s_instCircleVao->release();
    s_instCircleShader->release();

    if (s_markerType == MarkerType::UnionFlowBike && s_bikeTex)
        s_bikeTex->release();
    else if (s_markerType == MarkerType::Walker && s_walkerTex)
        s_walkerTex->release();
}

QString
GLUtil::extractWaypointEmoji(const QString &symbol)
{
    QString s = symbol.trimmed();
    if (s.isEmpty())
        return QString();

    if (s.startsWith(QStringLiteral("emoji-"), Qt::CaseInsensitive))
        s = s.mid(6).trimmed();

    if (s.isEmpty())
        return QString();

    // Accept strings containing Unicode emoji / pictographs / symbols
    // (surrogate pairs U+10000+ or BMP symbol blocks >= U+2000).
    // Ignore plain ASCII Garmin/Gaia names like "Flag, Green" or "red-pin".
    bool hasSymbolGlyph = false;
    for (int i = 0; i < int(s.size()); ++i) {
        const ushort u = s[i].unicode();
        if (QChar::isHighSurrogate(u) || u >= 0x2000) {
            hasSymbolGlyph = true;
            break;
        }
    }
    return hasSymbolGlyph ? s : QString();
}

QVector4D
GLUtil::waypointRingColour(const QString &name,
                           const QString &symbol,
                           const QString &layerName)
{
    const QString emoji = extractWaypointEmoji(symbol);
    const QString lowerName = name.toLower();
    const QString lowerLayer = layerName.toLower();

    static const QString kBouquet    = QString::fromUtf8("\xF0\x9F\x92\x90"); // 💐
    static const QString kFootprints = QString::fromUtf8("\xF0\x9F\x91\xA3"); // 👣
    static const QString kWater      = QString::fromUtf8("\xF0\x9F\x92\xA7"); // 💧
    static const QString kTree       = QString::fromUtf8("\xF0\x9F\x8C\xB3"); // 🌳
    static const QString kPalette    = QString::fromUtf8("\xF0\x9F\x8E\xA8"); // 🎨
    static const QString kCoconut    = QString::fromUtf8("\xF0\x9F\xA5\xA5"); // 🥥
    static const QString kNotebook   = QString::fromUtf8("\xF0\x9F\x93\x93"); // 📓

    static const QRegularExpression kPlantingPrefixRe(
        QStringLiteral("^\\s*(ps[a-z]*|p2[a-z]*)\\s*:"),
        QRegularExpression::CaseInsensitiveOption);

    const bool hasOtherExplicitEmoji =
        !emoji.isEmpty() && emoji != kFootprints && emoji != kBouquet;

    const bool isAnchor =
        (emoji == kBouquet) ||
        (!hasOtherExplicitEmoji && emoji != kFootprints &&
         (lowerLayer.contains(QStringLiteral("anchor")) ||
          lowerLayer.contains(QStringLiteral("garden")) ||
          lowerLayer.contains(QStringLiteral("official"))));

    const bool isPlanting =
        !isAnchor && !hasOtherExplicitEmoji &&
        ((emoji == kFootprints) ||
         kPlantingPrefixRe.match(name).hasMatch() ||
         lowerLayer.contains(QStringLiteral("planting")));

    if (isAnchor) {
        // Blue = includes Common Milkweed; Red = everything else
        static const QRegularExpression kAnchorCmwRe(
            QStringLiteral("\\b(cmw|common\\s+milkweed|mw)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kNonCommonMilkweedRe(
            QStringLiteral("\\b(butterfly|swamp|whorled|poke|purple|showy|green|wavy)\\s+milkweed\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kAnyMilkweedRe(
            QStringLiteral("\\bmilkweed\\b"),
            QRegularExpression::CaseInsensitiveOption);

        bool hasCmw = kAnchorCmwRe.match(lowerName).hasMatch();
        if (!hasCmw && kAnyMilkweedRe.match(lowerName).hasMatch()) {
            QString stripped = lowerName;
            stripped.remove(kNonCommonMilkweedRe);
            hasCmw = kAnyMilkweedRe.match(stripped).hasMatch();
        }
        return hasCmw
            ? QVector4D(0.11f, 0.44f, 0.92f, 1.0f)  // Blue (Common Milkweed)
            : QVector4D(0.86f, 0.15f, 0.15f, 1.0f); // Red (Everything else)
    }

    if (isPlanting) {
        // Purple = Assisted Dispersal of Common Milkweed (field seed pods -> good habitat)
        static const QRegularExpression kPurpleDirectRe(
            QStringLiteral("\\b(ad|assisted\\s+dispersal|dispersed|pod|pods|podworth)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kCmwWordRe(
            QStringLiteral("\\b(cmw|mw|milkweed)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kPurpleCmwContextRe(
            QStringLiteral("\\b(contents|seed\\s*head|fresh)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kDirectCountCmwRe(
            QStringLiteral(":\\s*\\d+\\s+cmw\\b"),
            QRegularExpression::CaseInsensitiveOption);

        if (kPurpleDirectRe.match(lowerName).hasMatch() ||
            (kCmwWordRe.match(lowerName).hasMatch() &&
             kPurpleCmwContextRe.match(lowerName).hasMatch()) ||
            kDirectCountCmwRe.match(lowerName).hasMatch())
        {
            return QVector4D(0.51f, 0.22f, 0.88f, 1.0f); // Purple
        }

        // Ignore destination habitat phrases ("into BES", "around CMW", etc.)
        static const QRegularExpression kHabitatSplitRe(
            QStringLiteral("\\b(into|around|beside|among|amid|in\\s+big|near|by|under|along|across)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        QString beforeHabitat = lowerName;
        QRegularExpressionMatch habMatch = kHabitatSplitRe.match(lowerName);
        if (habMatch.hasMatch())
            beforeHabitat = lowerName.left(habMatch.capturedStart());

        // Orange = Gifted or field-collected seeds
        static const QRegularExpression kOrangeTokensRe(
            QStringLiteral("\\b(lmw|lcmw|hmw|rmw|wsr|nea|cep|clf|jpw|pc|rc)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kOrangeSourceRe(
            QStringLiteral("\\b(field[- ]collected|wild[- ]collected|gifted|donated|home[- ]grown|headwaters|carey|natalia)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kOrangeLooseRe(
            QStringLiteral("\\bloose\\s+(mw|cmw|milkweed|hmw|nodding)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kOrangeSpeciesRe(
            QStringLiteral("\\b(white\\s+snakeroot|red\\s+columbine|columbine|evening\\s+primrose|primrose|nodding\\s+onion)\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kOrangeBeforeHabRe(
            QStringLiteral("\\b(cmw\\s+seeds?|milkweed\\s+seeds?|swamp\\s+milkweed)\\b"),
            QRegularExpression::CaseInsensitiveOption);

        if (kOrangeTokensRe.match(lowerName).hasMatch() ||
            lowerName.contains(QStringLiteral("r+mw")) ||
            kOrangeSourceRe.match(lowerName).hasMatch() ||
            kOrangeLooseRe.match(lowerName).hasMatch() ||
            kOrangeSpeciesRe.match(lowerName).hasMatch() ||
            kOrangeBeforeHabRe.match(beforeHabitat).hasMatch())
        {
            return QVector4D(0.93f, 0.44f, 0.08f, 1.0f); // Orange
        }

        return QVector4D(0.08f, 0.62f, 0.30f, 1.0f); // Green (Commercial seeds)
    }

    if (emoji == kWater)    return QVector4D(0.02f, 0.55f, 0.82f, 1.0f);
    if (emoji == kTree)     return QVector4D(0.10f, 0.52f, 0.26f, 1.0f);
    if (emoji == kPalette)  return QVector4D(0.85f, 0.52f, 0.06f, 1.0f);
    if (emoji == kCoconut)  return QVector4D(0.58f, 0.31f, 0.12f, 1.0f);
    if (emoji == kNotebook) return QVector4D(0.32f, 0.40f, 0.52f, 1.0f);

    return QVector4D(0.08f, 0.58f, 0.56f, 1.0f); // Teal default
}

void
GLUtil::setWaypointMarkerSettings(WaypointMarkerType type, float sizeScale,
                                  bool syncToPlayback, bool fadeWithComet,
                                  bool showRing, bool showUnmatched)
{
    s_waypointSettingsLoaded = true;
    s_waypointType = type;
    s_waypointSizeScale = qBound(0.2f, sizeScale, 5.0f);
    s_waypointSyncToPlayback = syncToPlayback;
    s_waypointFadeWithComet = fadeWithComet;
    s_waypointShowRing = showRing;
    s_waypointShowUnmatched = showUnmatched;
}

GLUtil::WaypointMarkerType
GLUtil::waypointMarkerType()
{
    ensureWaypointSettingsLoaded();
    return s_waypointType;
}

float
GLUtil::waypointSizeScale()
{
    ensureWaypointSettingsLoaded();
    return s_waypointSizeScale;
}

bool
GLUtil::waypointSyncToPlayback()
{
    ensureWaypointSettingsLoaded();
    return s_waypointSyncToPlayback;
}

bool
GLUtil::waypointFadeWithComet()
{
    ensureWaypointSettingsLoaded();
    return s_waypointFadeWithComet;
}

bool
GLUtil::waypointShowRing()
{
    ensureWaypointSettingsLoaded();
    return s_waypointShowRing;
}

bool
GLUtil::waypointShowUnmatched()
{
    ensureWaypointSettingsLoaded();
    return s_waypointShowUnmatched;
}

void
GLUtil::beginWaypointBatch(const ViewCtx &viewCtx)
{
    ensureWaypointSettingsLoaded();
    s_inWaypointBatch = true;
    s_wptBatchW2C = viewCtx.getWorldToCamera();
    s_wptBatchProj = viewCtx.getProjection();
    s_waypointInstances.clear();
    for (auto it = s_waypointBuckets.begin(); it != s_waypointBuckets.end(); ++it)
        it.value().clear();
}

bool
GLUtil::inWaypointBatch()
{
    return s_inWaypointBatch;
}

void
GLUtil::queueWaypoint(double worldX, double worldY, float radius,
                      const QVector4D &color,
                      const QString &emoji)
{
    if (!s_inWaypointBatch || s_waypointType == WaypointMarkerType::None)
        return;
    CircleInstanceData d;
    d.x = float(s_wptBatchW2C.x + worldX);
    d.y = float(s_wptBatchW2C.y + worldY);
    d.radius = radius;
    d.dirX = 1.0f;
    d.r = color.x();
    d.g = color.y();
    d.b = color.z();
    d.a = color.w();

    if (s_waypointType == WaypointMarkerType::FromGpxFile) {
        static const QString kFallbackEmoji = QString::fromUtf8("\xF0\x9F\x8C\xB1"); // 🌱
        const QString &key = emoji.isEmpty() ? kFallbackEmoji : emoji;
        s_waypointBuckets[key].push_back(d);
    } else {
        s_waypointInstances.push_back(d);
    }
}

void
GLUtil::endWaypointBatch()
{
    s_inWaypointBatch = false;
    if (s_waypointType == WaypointMarkerType::None)
        return;

    ensureInstancedCirclePipeline();
    QOpenGLFunctions_4_1_Core *f = GLUtil::gl();

    const int emojiShaderMode = s_waypointShowRing ? 5 : 3;
    const float emojiBoost = s_waypointShowRing ? 2.35f : 1.95f;

    if (s_waypointType == WaypointMarkerType::FromGpxFile) {
        std::vector<QPair<QOpenGLTexture*, const std::vector<CircleInstanceData>*>> drawBatches;
        for (auto it = s_waypointBuckets.constBegin(); it != s_waypointBuckets.constEnd(); ++it) {
            if (it.value().empty())
                continue;
            QOpenGLTexture *tex = getEmojiTexture(it.key(), WaypointMarkerType::Seedling);
            if (tex)
                drawBatches.push_back({tex, &it.value()});
        }
        if (drawBatches.empty())
            return;

        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        s_instCircleShader->bind();
        s_instCircleShader->setUniformValue("uProj", s_wptBatchProj);
        s_instCircleShader->setUniformValue("uSizeScale", s_waypointSizeScale * emojiBoost);
        s_instCircleShader->setUniformValue("uMarkerType", emojiShaderMode);
        s_instCircleShader->setUniformValue("uSpriteTex", 0);

        s_instCircleVao->bind();
        s_instCircleDataVbo->bind();
        for (const auto &batch : drawBatches) {
            batch.first->bind(0);
            s_instCircleDataVbo->allocate(
                batch.second->data(),
                int(batch.second->size() * sizeof(CircleInstanceData)));
            f->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4,
                                     GLsizei(batch.second->size()));
            batch.first->release();
        }
        s_instCircleVao->release();
        s_instCircleShader->release();
        return;
    }

    if (s_waypointInstances.empty())
        return;

    bool isDot = (s_waypointType == WaypointMarkerType::ClassicDot);
    QOpenGLTexture *tex = isDot
        ? nullptr
        : getEmojiTexture(presetEmojiForType(s_waypointType), s_waypointType);
    int shaderMarkerMode = isDot ? 0 : emojiShaderMode;
    float baseSpriteBoost = isDot ? 1.0f : emojiBoost;

    f->glEnable(GL_BLEND);
    f->glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (tex)
        tex->bind(0);

    s_instCircleShader->bind();
    s_instCircleShader->setUniformValue("uProj", s_wptBatchProj);
    s_instCircleShader->setUniformValue("uSizeScale", s_waypointSizeScale * baseSpriteBoost);
    s_instCircleShader->setUniformValue("uMarkerType", shaderMarkerMode);
    s_instCircleShader->setUniformValue("uSpriteTex", 0);

    s_instCircleVao->bind();
    s_instCircleDataVbo->bind();
    s_instCircleDataVbo->allocate(
        s_waypointInstances.data(),
        int(s_waypointInstances.size() * sizeof(CircleInstanceData)));
    f->glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4,
                             GLsizei(s_waypointInstances.size()));
    s_instCircleVao->release();
    s_instCircleShader->release();

    if (tex)
        tex->release();
}
