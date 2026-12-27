#ifndef TRACKLAYER_H
#define TRACKLAYER_H

#include "Layer.h"
#include "PathUtil.h"
#include "TrackColourEngine.h"
#include "Types.h"
#include "ViewCtx.h"

#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLVertexArrayObject>
#include <QVector>
#include <QVector4D>

#include <cstdint>
#include <memory>
#include <vector>

struct TrackBatchSegment
{
    float ax, ay;
    float bx, by;
    float timeStart;
    float timeEnd;
    float rA, gA, bA;
    float rB, gB, bB;
    float width;
};

class TrackLayer;
typedef std::shared_ptr<TrackLayer> TrackLayerPtr;

class TrackLayer : public Layer
{
public:

    enum {
        Pass_UnselectedPath = PassLayer_Track,
        Pass_SelectedPath = PassLayer_Track + 1,
        Pass_Waypoints = PassLayer_Track + 2,
        Pass_Particles = PassLayer_Track + 3,
        Pass_Count
    } TrackLayerPasses;

    TrackLayer(Track *track);

    virtual ~TrackLayer();

    virtual QString name() const;

    void setName(const QString &name);

    virtual QString sport() const;

    void setSport(const QString &sport);

    virtual QDateTime startTime() const;

    virtual unsigned int duration() const;

    unsigned int rawDuration() const { return _duration; }

    virtual PassMap passes() const;

    virtual void project(const Projection&);

    virtual void draw(uint pass, const ViewCtx&, const TimeCtx&);

    virtual BoundingBox getBoundingBox() const;

    const BoundingBox& lonLatBounds() const { return _lonLatBounds; }

    virtual MapPoint position() const;

    virtual bool ephemeral() const;

    virtual bool userEditable() const;

    virtual QString sourceFilePath() const;

    const ColorA& getTrackColor() const;

    void setTrackColor(const ColorA &color);

    unsigned int getTrackWidth() const;

    void setTrackWidth(unsigned int width);

    const Track* getTrack() const;

    int waypointCount() const;

    int matchedWaypointCount() const;

    bool isWaypointOnly() const;

    qint64 startEpoch() const;

    qint64 endEpoch() const;

    const Path& hiResPath() const { return _path_hi; }

    float timeOffsetSeconds() const { return _timeOffsetSeconds; }

    void matchStandaloneWaypointsToTracks(const QList<TrackLayerPtr> &trackLayers);

    void applyColourConfig(const TrackColourConfig &cfg,
                           const MetricPercentiles &pct);

    const RawTrackMetrics& rawMetrics();

    void setWhiteBackground(bool whiteBg);

    void setTimeOfDayMode(bool enabled);

    bool timeOfDayMode() const { return _timeOfDayMode; }

    bool activeParticlePosition(double mapSeconds,
                                MapPoint *outWorldPos,
                                float *outDirX = nullptr,
                                bool skipGaps = false) const;

    bool isProjected() const { return _projected; }

    void appendBatchSegments(int lodLevel,
                             const MapPoint &batchOrigin,
                             std::vector<TrackBatchSegment> &out);

    static uint64_t batchRevision();

    static void bumpBatchRevision();

    static double cometFadeSeconds();

    static void setCometFadeSeconds(double seconds);

protected:

    struct ProjectedWaypoint {
        MapPoint worldPos;
        float relTime;
        qint64 epochTime;
        float localTodSeconds;
        bool hasTime;
        bool hasMatchedTrackTime;
        float matchedRelTime;
        float matchedTodSeconds;
        float mercScale;
        QString name;
        QString emoji;
        QVector4D ringColor;
    };

    struct PathMesh {
        QOpenGLVertexArrayObject vao;
        QOpenGLBuffer vbo;
        QOpenGLBuffer pointData;
        int numVerts;
        PathMesh() :
            vbo(QOpenGLBuffer::VertexBuffer),
            pointData(QOpenGLBuffer::VertexBuffer),
            numVerts(0) {}
    };

    static QOpenGLShaderProgram* _sharedShader();

    void _setup();

    void _makeVbo(const Path &path, PathMesh &mesh);

    QVector<QVector4D> _buildPointData(const Path &path);

    void _refreshPointDataBuffers();

    bool _hasGapInTimeSpan(float tStart, float tEnd) const;

    void _drawWaypoints(const ViewCtx&, const TimeCtx&);

    void _drawParticle(const ViewCtx&, const TimeCtx&);

    bool _findTime(const Path &path,
                   float time,
                   Path::const_iterator *it) const;

    Track *_track;

    BoundingBox _bounds;

    BoundingBox _lonLatBounds;

    MapPoint _positionOffset;

    Path _path_hi, _path_md, _path_lo, _path_xlo;

    PathMesh _vboHi, _vboMd, _vboLo, _vboXLo;

    QVector<ProjectedWaypoint> _projectedWaypoints;

    bool _isSetup;

    bool _projected;

    QDateTime _startTime;

    float _timeOffsetSeconds;

    bool _timeOfDayMode;

    unsigned int _duration;

    ColorA _trackColor;

    unsigned int _trackWidth;

    TrackColourConfig _colourConfig;

    MetricPercentiles _percentiles;

    RawTrackMetrics _rawMetrics;

    bool _rawMetricsComputed;

    bool _pointDataDirty;

    bool _whiteBg;

    bool _hasLoadedTrackSiblings;

};

#endif
