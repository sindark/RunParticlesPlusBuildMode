#ifndef GLUTIL_H
#define GLUTIL_H

#include <QMatrix4x4>
#include <QOpenGLFunctions_4_1_Core>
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
        Seedling = 0,
        Bouquet = 1,
        Footprints = 2,
        Butterfly = 3,
        Camera = 4,
        Pin = 5,
        Star = 6,
        ClassicDot = 7,
        None = 8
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

    void setWaypointMarkerSettings(WaypointMarkerType type, float sizeScale,
                                   bool syncToPlayback, bool fadeWithComet);

    WaypointMarkerType waypointMarkerType();

    float waypointSizeScale();

    bool waypointSyncToPlayback();

    bool waypointFadeWithComet();

    void beginWaypointBatch(const ViewCtx &viewCtx);

    void queueWaypoint(double worldX, double worldY, float radius,
                       const QVector4D &color);

    bool inWaypointBatch();

    void endWaypointBatch();
}

#endif
