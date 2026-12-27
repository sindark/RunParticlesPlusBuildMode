#ifndef GLUTIL_H
#define GLUTIL_H

#include <QMatrix4x4>
#include <QOpenGLFunctions_4_1_Core>
#include <QString>
#include <QVector4D>

#include "Types.h"

class ViewCtx;

namespace GLUtil
{
    enum class MarkerType {
        ClassicDot = 0,
        GlowSpark = 1,
        Diamond = 2,
        UnionFlowBike = 3,
        Walker = 4,
        None = 5
    };

    enum class WaypointMarkerType {
        FromGpxFile = 0,
        Seedling = 1,
        Bouquet = 2,
        Footprints = 3,
        Butterfly = 4,
        Camera = 5,
        Pin = 6,
        Star = 7,
        ClassicDot = 8,
        None = 9
    };

    QOpenGLFunctions_4_1_Core* gl();

    void drawUnitQuad();

    void drawCircle(const QMatrix4x4 &mvp, const QVector4D &color,
                    float radius, bool filled);

    void setMarkerSettings(MarkerType type, float sizeScale);

    MarkerType markerType();

    float markerSizeScale();

    void beginCircleBatch(const ViewCtx &viewCtx);

    void queueCircle(double worldX, double worldY, float radius,
                     const QVector4D &color, float dirX = 1.0f);

    bool inCircleBatch();

    void endCircleBatch();

    QString extractWaypointEmoji(const QString &symbol);

    QVector4D waypointRingColour(const QString &name,
                                 const QString &symbol,
                                 const QString &layerName);

    void setWaypointMarkerSettings(WaypointMarkerType type, float sizeScale,
                                   bool syncToPlayback, bool fadeWithComet,
                                   bool showRing = true,
                                   bool showUnmatched = false);

    WaypointMarkerType waypointMarkerType();

    float waypointSizeScale();

    bool waypointSyncToPlayback();

    bool waypointFadeWithComet();

    bool waypointShowRing();

    bool waypointShowUnmatched();

    void beginWaypointBatch(const ViewCtx &viewCtx);

    void queueWaypoint(double worldX, double worldY, float radius,
                       const QVector4D &color,
                       const QString &emoji = QString());

    bool inWaypointBatch();

    void endWaypointBatch();
}

#endif
