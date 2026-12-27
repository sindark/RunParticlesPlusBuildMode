#include "TrackLayer.h"

#include <QColor>
#include <QDebug>
#include <QMatrix4x4>
#include <QMessageBox>
#include <QSettings>
#include <QTime>
#include <QVector2D>
#include <QVector4D>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <limits>
#include <vector>

#include "GLUtil.h"
#include "Util.h"

const ColorA SelectedColor = ColorA(1.f, 1.f, 1.f, 1.f);

namespace {
    std::atomic<uint64_t> s_batchRevision{1};
    std::atomic<double> s_cometFadeSeconds{0.0};
}

uint64_t
TrackLayer::batchRevision()
{
    return s_batchRevision.load();
}

void
TrackLayer::bumpBatchRevision()
{
    s_batchRevision.fetch_add(1);
}

double
TrackLayer::cometFadeSeconds()
{
    return s_cometFadeSeconds.load();
}

void
TrackLayer::setCometFadeSeconds(double seconds)
{
    s_cometFadeSeconds.store(std::max(0.0, seconds));
}

QOpenGLShaderProgram*
TrackLayer::_sharedShader()
{
    static QOpenGLShaderProgram *s_shader = nullptr;
    if (!s_shader) {
        s_shader = new QOpenGLShaderProgram();
        Util::loadGLSLShader(QOpenGLShader::Vertex, ":track1.vert", s_shader);
        Util::loadGLSLShader(QOpenGLShader::Geometry, ":track1.geom", s_shader);
        Util::loadGLSLShader(QOpenGLShader::Fragment, ":track1.frag", s_shader);
        if (!s_shader->link()) {
            QString details = s_shader->log();
            qWarning() << "Failed to link track shader:" << details;
            static bool shownShaderErr = false;
            if (!shownShaderErr) {
                shownShaderErr = true;
                QMessageBox::warning(nullptr, "Track Shader Error", details);
            }
        }
    }
    return s_shader;
}

TrackLayer::TrackLayer(Track *track) : Layer(),
    _track(track),
    _positionOffset(0., 0.),
    _isSetup(false),
    _projected(false),
    _timeOffsetSeconds(0.0f),
    _timeOfDayMode(false),
    _duration(0),
    _trackColor(1.f, 1.f, 1.f, 1.f),
    _trackWidth(3),
    _colourConfig(TrackColourConfig::load()),
    _rawMetricsComputed(false),
    _pointDataDirty(false),
    _whiteBg(QSettings().value("tiles/providerId", "osm_dark").toString() == "none_white"),
    _hasLoadedTrackSiblings(false)
{
    _timeOfDayMode = _colourConfig.timeOfDayMode;
    bool initBounds = false;
    auto expandLonLat = [&](const LonLat &pos) {
        if (!initBounds) {
            _lonLatBounds = BoundingBox(pos, pos);
            initBounds = true;
        } else {
            _lonLatBounds.upperLeft.x = std::min(_lonLatBounds.upperLeft.x, pos.x);
            _lonLatBounds.upperLeft.y = std::max(_lonLatBounds.upperLeft.y, pos.y);
            _lonLatBounds.lowerRight.x = std::max(_lonLatBounds.lowerRight.x, pos.x);
            _lonLatBounds.lowerRight.y = std::min(_lonLatBounds.lowerRight.y, pos.y);
        }
    };

    if (_track && !_track->points.isEmpty()) {
        _startTime = QDateTime::fromSecsSinceEpoch(_track->points.first().time);
        QTime localClock = _startTime.time();
        _timeOffsetSeconds = float(localClock.hour() * 3600 +
                                   localClock.minute() * 60 +
                                   localClock.second());
        time_t span = _track->points.last().time - _track->points.first().time;
        _duration = (span > 0) ? (unsigned int)(span) : 0;

        for (const TrackPoint &pt : _track->points)
            expandLonLat(pt.pos);
    } else if (_track && !_track->waypoints.isEmpty()) {
        qint64 earliest = std::numeric_limits<qint64>::max();
        bool foundTime = false;
        for (const Waypoint &wpt : _track->waypoints) {
            if (wpt.hasTime && wpt.time < earliest) {
                earliest = wpt.time;
                foundTime = true;
            }
        }
        if (foundTime) {
            _startTime = QDateTime::fromSecsSinceEpoch(earliest);
            QTime localClock = _startTime.time();
            _timeOffsetSeconds = float(localClock.hour() * 3600 +
                                       localClock.minute() * 60 +
                                       localClock.second());
        }
    }
    if (_track) {
        for (const Waypoint &wpt : _track->waypoints)
            expandLonLat(wpt.pos);
    }
    bumpBatchRevision();
}

TrackLayer::~TrackLayer()
{
    delete _track;
    bumpBatchRevision();
}

void
TrackLayer::setWhiteBackground(bool whiteBg)
{
    _whiteBg = whiteBg;
    bumpBatchRevision();
}

void
TrackLayer::setTimeOfDayMode(bool enabled)
{
    if (_timeOfDayMode != enabled) {
        _timeOfDayMode = enabled;
        _colourConfig.timeOfDayMode = enabled;
        bumpBatchRevision();
    }
}

QString
TrackLayer::name() const
{
    if (_track)
        return _track->name;
    return QString();
}

void
TrackLayer::setName(const QString &name)
{
    if (_track) {
        _track->name = name;
        emit layerUpdated();
    }
}

QString
TrackLayer::sport() const
{
    if (_track)
        return _track->sport;
    return QString();
}

void
TrackLayer::setSport(const QString &sport)
{
    if (_track) {
        _track->sport = sport;
        emit layerUpdated();
    }
}

QString
TrackLayer::sourceFilePath() const
{
    if (_track)
        return _track->sourceFilePath;
    return QString();
}

QDateTime
TrackLayer::startTime() const
{
    return _startTime;
}

unsigned int
TrackLayer::duration() const
{
    return _timeOfDayMode ? (unsigned int)(_timeOffsetSeconds + float(_duration)) : _duration;
}

PassMap
TrackLayer::passes() const
{
    PassMap passes;
    passes.insert(Pass_UnselectedPath);
    passes.insert(Pass_SelectedPath);
    passes.insert(Pass_Waypoints);
    passes.insert(Pass_Particles);
    return passes;
}

bool
TrackLayer::ephemeral() const
{
    return false;
}

bool
TrackLayer::userEditable() const
{
    return true;
}

const RawTrackMetrics&
TrackLayer::rawMetrics()
{
    if (!_rawMetricsComputed) {
        _rawMetrics = TrackColourEngine::computeRawMetrics(_track, _colourConfig);
        _rawMetricsComputed = true;
    }
    return _rawMetrics;
}

void
TrackLayer::applyColourConfig(const TrackColourConfig &cfg,
                              const MetricPercentiles &pct)
{
    bool recomputeRaw =
        !_rawMetricsComputed ||
        (cfg.gapFilterEnabled != _colourConfig.gapFilterEnabled) ||
        (std::abs(cfg.gapThresholdMeters - _colourConfig.gapThresholdMeters) > 1e-4) ||
        (cfg.breakOnTrackSegment != _colourConfig.breakOnTrackSegment);

    _colourConfig = cfg;
    _timeOfDayMode = cfg.timeOfDayMode;
    _percentiles = pct;
    if (recomputeRaw)
        _rawMetricsComputed = false;
    _pointDataDirty = true;
    bumpBatchRevision();
}

static Path
simplifyPreservingBreaks(const Path &input,
                         const QVector<bool> &breakBefore,
                         double epsilon,
                         QVector<bool> *outBreakBefore)
{
    Path result;
    if (outBreakBefore)
        outBreakBefore->clear();
    const int n = int(input.size());
    if (n == 0)
        return result;

    int runStart = 0;
    while (runStart < n) {
        int runEnd = runStart + 1;
        while (runEnd < n &&
               !(runEnd < int(breakBefore.size()) && breakBefore[runEnd])) {
            ++runEnd;
        }
        Path run = input.mid(runStart, runEnd - runStart);
        Path simplified = (run.size() >= 3)
            ? PathUtil::DouglasPeucker(run, epsilon)
            : run;
        for (int k = 0; k < int(simplified.size()); ++k) {
            result.push_back(simplified[k]);
            if (outBreakBefore) {
                bool isBreak = (k == 0 && runStart > 0);
                outBreakBefore->push_back(isBreak);
            }
        }
        runStart = runEnd;
    }
    return result;
}

void
TrackLayer::project(const Projection &projection)
{
    _bounds = BoundingBox();
    bool boundsInitialized = false;
    _path_hi.clear();
    _path_md.clear();
    _path_lo.clear();
    _path_xlo.clear();
    _projectedWaypoints.clear();

    if (!_track || (_track->points.isEmpty() && _track->waypoints.isEmpty())) {
        _projected = true;
        bumpBatchRevision();
        return;
    }

    auto expandBounds = [&](const MapPoint &worldPt) {
        if (!boundsInitialized) {
            _bounds = BoundingBox(worldPt, worldPt);
            boundsInitialized = true;
        } else {
            _bounds.upperLeft.x = std::min(_bounds.upperLeft.x, worldPt.x);
            _bounds.upperLeft.y = std::max(_bounds.upperLeft.y, worldPt.y);
            _bounds.lowerRight.x = std::max(_bounds.lowerRight.x, worldPt.x);
            _bounds.lowerRight.y = std::min(_bounds.lowerRight.y, worldPt.y);
        }
    };

    const QList<TrackPoint> &pts = _track->points;
    const int numPts = int(pts.size());
    qint64 startSec = 0;
    qint64 endSec = 0;

    if (numPts > 0) {
        startSec = pts.first().time;
        endSec = pts.last().time;
        _positionOffset = projection.toProjection(pts.first().pos);
        MapPoint lastPt(std::numeric_limits<double>::infinity(),
                        std::numeric_limits<double>::infinity());

        QVector<bool> hiBreakBefore;
        bool pendingBreak = false;
        hiBreakBefore.reserve(numPts);

        for (int i = 0; i < numPts; ++i) {
            const TrackPoint &pt = pts[i];
            if (i > 0) {
                double stepM = TrackColourEngine::haversineMeters(pts[i - 1].pos, pt.pos);
                if (pt.segmentBreak || stepM > 50.0)
                    pendingBreak = true;
            }

            MapPoint worldPt = projection.toProjection(pt.pos);
            expandBounds(worldPt);
            MapPoint relPt = worldPt - _positionOffset;
            if (!pendingBreak && !_path_hi.isEmpty() && glm::length(relPt - lastPt) < 4.)
                continue;
            lastPt = relPt;
            PathPoint newPt;
            newPt.pos = relPt;
            newPt.time = float(pt.time - startSec);
            _path_hi.push_back(newPt);
            hiBreakBefore.push_back((_path_hi.size() > 1) ? pendingBreak : false);
            pendingBreak = false;
        }

        QVector<bool> mdBreaks;
        QVector<bool> loBreaks;
        _path_md = simplifyPreservingBreaks(_path_hi, hiBreakBefore, 16., &mdBreaks);
        _path_lo = simplifyPreservingBreaks(_path_md, mdBreaks, 50., &loBreaks);
        _path_xlo = simplifyPreservingBreaks(_path_lo, loBreaks, 200., nullptr);
    } else if (!_track->waypoints.isEmpty()) {
        _positionOffset = projection.toProjection(_track->waypoints.first().pos);
    }

    if (!_track->waypoints.isEmpty()) {
        _projectedWaypoints.reserve(_track->waypoints.size());
        const float durSec = float(std::max<qint64>(0, endSec - startSec));
        for (const Waypoint &wpt : _track->waypoints) {
            ProjectedWaypoint pw;
            pw.worldPos = projection.toProjection(wpt.pos);
            expandBounds(pw.worldPos);
            pw.epochTime = wpt.time;
            pw.hasTime = wpt.hasTime;
            pw.hasMatchedTrackTime = false;
            pw.matchedRelTime = 0.0f;
            pw.localTodSeconds = 0.0f;
            pw.name = wpt.name;
            pw.emoji = GLUtil::extractWaypointEmoji(wpt.symbol);

            if (wpt.hasTime) {
                QTime lt = QDateTime::fromSecsSinceEpoch(wpt.time).time();
                pw.localTodSeconds = float(lt.hour() * 3600 + lt.minute() * 60 + lt.second());
            }

            if (numPts > 0) {
                if (wpt.hasTime && wpt.time >= startSec - 300 && wpt.time <= endSec + 300) {
                    pw.relTime = std::clamp(float(wpt.time - startSec), 0.0f, durSec);
                } else {
                    // Fallback: appear when the track passes closest to this waypoint
                    double bestDist = std::numeric_limits<double>::infinity();
                    float bestRel = 0.0f;
                    for (int i = 0; i < numPts; ++i) {
                        double d = TrackColourEngine::haversineMeters(wpt.pos, pts[i].pos);
                        if (d < bestDist) {
                            bestDist = d;
                            bestRel = std::max(0.0f, float(pts[i].time - startSec));
                        }
                    }
                    pw.relTime = bestRel;
                }
            } else {
                pw.relTime = 0.0f;
            }
            _projectedWaypoints.push_back(pw);
        }
    }

    _pointDataDirty = true;
    _projected = true;
    bumpBatchRevision();
}

void
TrackLayer::appendBatchSegments(int lodLevel,
                                const MapPoint &batchOrigin,
                                std::vector<TrackBatchSegment> &out)
{
    if (!_projected || !_visible || _path_hi.size() < 2)
        return;

    const Path *src = &_path_hi;
    if (lodLevel == 3)
        src = &_path_xlo;
    else if (lodLevel == 2)
        src = &_path_lo;
    else if (lodLevel == 1)
        src = &_path_md;

    if (src->size() < 2)
        return;

    QVector<QVector4D> ptData = _buildPointData(*src);
    if (ptData.size() < int(src->size()) + 2)
        return;

    MapPoint delta = _positionOffset - batchOrigin;
    float dx = float(delta.x);
    float dy = float(delta.y);
    float w = float(_trackWidth);
    const int n = int(src->size());
    const float offset = _timeOfDayMode ? _timeOffsetSeconds : 0.0f;

    for (int i = 1; i < n; ++i) {
        const QVector4D &dA = ptData[i];
        const QVector4D &dB = ptData[i + 1];
        if (_colourConfig.gapFilterEnabled &&
            dB.w() > float(_colourConfig.gapThresholdMeters)) {
            continue;
        }
        const PathPoint &pA = (*src)[i - 1];
        const PathPoint &pB = (*src)[i];
        TrackBatchSegment seg;
        seg.ax = dx + float(pA.pos.x);
        seg.ay = dy + float(pA.pos.y);
        seg.bx = dx + float(pB.pos.x);
        seg.by = dy + float(pB.pos.y);
        seg.timeStart = pA.time + offset;
        seg.timeEnd = pB.time + offset;
        seg.rA = dA.x();
        seg.gA = dA.y();
        seg.bA = dA.z();
        seg.rB = dB.x();
        seg.gB = dB.y();
        seg.bB = dB.z();
        seg.width = w;
        out.push_back(seg);
    }
}

void
TrackLayer::draw(uint pass, const ViewCtx &viewCtx, const TimeCtx &timeCtx)
{
    if (!_projected || !_visible)
        return;

    if (pass == Pass_Waypoints) {
        _drawWaypoints(viewCtx, timeCtx);
        return;
    }

    if (_path_hi.size() < 2)
        return;

    const BoundingBox &vp = viewCtx.getBoundingBox();
    if (_bounds.valid() && vp.valid()) {
        if (_bounds.lowerRight.x < vp.upperLeft.x ||
            _bounds.upperLeft.x > vp.lowerRight.x ||
            _bounds.upperLeft.y < vp.lowerRight.y ||
            _bounds.lowerRight.y > vp.upperLeft.y) {
            return;
        }
    }

    bool selected = viewCtx.isSelected(id());

    if ((pass == Pass_UnselectedPath && !selected) ||
        (pass == Pass_SelectedPath && selected))
    {
        if (!_isSetup)
            _setup();

        if (_pointDataDirty) {
            _refreshPointDataBuffers();
            _pointDataDirty = false;
        }

        const Path *activePath = &_path_hi;
        PathMesh *mesh = &_vboHi;
        double res = viewCtx.getResolution();
        if (res > 120.) {
            activePath = &_path_xlo;
            mesh = &_vboXLo;
        } else if (res > 20.) {
            activePath = &_path_lo;
            mesh = &_vboLo;
        } else if (res > 5.) {
            activePath = &_path_md;
            mesh = &_vboMd;
        }

        if (mesh->numVerts <= 0)
            return;

        const float offset = _timeOfDayMode ? _timeOffsetSeconds : 0.0f;
        float localT = float(timeCtx.getMapSeconds()) - offset;
        if (localT < 0.0f)
            return;

        int drawCount = mesh->numVerts;
        if (localT < float(_duration)) {
            auto endIt = std::upper_bound(
                activePath->begin(), activePath->end(), localT,
                [](float t, const PathPoint &pt) { return t < pt.time; });
            int completedVerts = int(endIt - activePath->begin());
            if (completedVerts < 2)
                return;
            drawCount = std::min(mesh->numVerts, completedVerts + 2);
        }

        QOpenGLFunctions_4_1_Core *f = GLUtil::gl();
        f->glEnable(GL_BLEND);
        f->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

        QOpenGLShaderProgram *shader = _sharedShader();
        shader->bind();

        ColorA selCol = _whiteBg ? ColorA(0.1f, 0.1f, 0.1f, 1.f) : SelectedColor;
        ColorA col = selected ? selCol : _trackColor;
        float thickness = selected ? float(_trackWidth * 2) : float(_trackWidth);
        bool usePointColor = !selected &&
            (_colourConfig.mode == TrackColourMode::BySpeed ||
             _colourConfig.mode == TrackColourMode::BySlope ||
             _colourConfig.mode == TrackColourMode::ByElevation);

        QMatrix4x4 mvp = viewCtx.getProjection();
        MapPoint w2c = viewCtx.getWorldToCamera() + _positionOffset;
        mvp.translate(float(w2c.x), float(w2c.y), 0.f);

        shader->setUniformValue("mvp", mvp);
        shader->setUniformValue("uColor",
                                QVector4D(col.r, col.g, col.b, col.a));
        shader->setUniformValue("uUsePointColor", usePointColor ? 1 : 0);
        shader->setUniformValue("uLineAlpha", _whiteBg ? 0.88f : 0.50f);
        shader->setUniformValue("THICKNESS", thickness);
        shader->setUniformValue("MITER_LIMIT", 0.5f);
        shader->setUniformValue("WIN_SCALE",
                                QVector2D(viewCtx.getViewportWidth(),
                                          viewCtx.getViewportHeight()));
        shader->setUniformValue("TIME_SECONDS", localT);
        shader->setUniformValue("uFadeDurationSeconds", float(cometFadeSeconds()));
        shader->setUniformValue("uGapFilterEnabled",
                                _colourConfig.gapFilterEnabled ? 1 : 0);
        shader->setUniformValue("uGapThresholdMeters",
                                float(_colourConfig.gapThresholdMeters));

        mesh->vao.bind();
        f->glDrawArrays(GL_LINE_STRIP_ADJACENCY, 0, drawCount);
        mesh->vao.release();
        shader->release();
    } else if (pass == Pass_Particles) {
        _drawParticle(viewCtx, timeCtx);
    }
}

BoundingBox
TrackLayer::getBoundingBox() const
{
    return _bounds;
}

MapPoint
TrackLayer::position() const
{
    return _positionOffset;
}

const ColorA&
TrackLayer::getTrackColor() const
{
    return _trackColor;
}

void
TrackLayer::setTrackColor(const ColorA &color)
{
    _trackColor = color;
    bumpBatchRevision();
    emit layerUpdated();
}

unsigned int
TrackLayer::getTrackWidth() const
{
    return _trackWidth;
}

void
TrackLayer::setTrackWidth(unsigned int width)
{
    _trackWidth = width;
    bumpBatchRevision();
    emit layerUpdated();
}

const Track*
TrackLayer::getTrack() const
{
    return _track;
}

int
TrackLayer::waypointCount() const
{
    return _track ? int(_track->waypoints.size()) : 0;
}

bool
TrackLayer::isWaypointOnly() const
{
    return _track && _track->points.isEmpty() && !_track->waypoints.isEmpty();
}

qint64
TrackLayer::startEpoch() const
{
    return (_track && !_track->points.isEmpty()) ? _track->points.first().time : 0;
}

qint64
TrackLayer::endEpoch() const
{
    return (_track && !_track->points.isEmpty()) ? _track->points.last().time : 0;
}

void
TrackLayer::matchStandaloneWaypointsToTracks(const QList<TrackLayerPtr> &trackLayers)
{
    if (!isWaypointOnly() || !_projected)
        return;

    struct TrackSpan {
        qint64 t0;
        qint64 t1;
        unsigned int dur;
    };
    std::vector<TrackSpan> spans;
    spans.reserve(size_t(trackLayers.size()));
    for (const TrackLayerPtr &trk : trackLayers) {
        if (!trk || trk.get() == this || trk->isWaypointOnly())
            continue;
        qint64 t0 = trk->startEpoch();
        qint64 t1 = trk->endEpoch();
        if (t0 > 0 && t1 >= t0)
            spans.push_back({t0, t1, trk->rawDuration()});
    }

    _hasLoadedTrackSiblings = !spans.empty();

    std::sort(spans.begin(), spans.end(),
              [](const TrackSpan &a, const TrackSpan &b) { return a.t0 < b.t0; });

    std::vector<qint64> prefixMaxEnd(spans.size(), 0);
    qint64 runMax = 0;
    for (size_t i = 0; i < spans.size(); ++i) {
        if (spans[i].t1 > runMax)
            runMax = spans[i].t1;
        prefixMaxEnd[i] = runMax;
    }

    const qint64 kToleranceSec = 300;
    for (ProjectedWaypoint &pw : _projectedWaypoints) {
        pw.hasMatchedTrackTime = false;
        pw.matchedRelTime = 0.0f;
        if (!pw.hasTime || spans.empty())
            continue;

        auto upper = std::upper_bound(
            spans.begin(), spans.end(), pw.epochTime + kToleranceSec,
            [](qint64 limit, const TrackSpan &s) { return limit < s.t0; });
        if (upper == spans.begin())
            continue;

        qint64 bestSpanDist = std::numeric_limits<qint64>::max();
        size_t idx = size_t(upper - spans.begin());
        while (idx > 0) {
            --idx;
            if (prefixMaxEnd[idx] < pw.epochTime - kToleranceSec)
                break;
            const TrackSpan &s = spans[idx];
            if (pw.epochTime >= s.t0 - kToleranceSec && pw.epochTime <= s.t1 + kToleranceSec) {
                qint64 dist = 0;
                if (pw.epochTime < s.t0) dist = s.t0 - pw.epochTime;
                else if (pw.epochTime > s.t1) dist = pw.epochTime - s.t1;
                if (dist < bestSpanDist) {
                    bestSpanDist = dist;
                    pw.hasMatchedTrackTime = true;
                    pw.matchedRelTime = std::clamp(
                        float(pw.epochTime - s.t0), 0.0f, float(s.dur));
                }
            }
        }
    }
}

void
TrackLayer::_setup()
{
    _sharedShader();

    _makeVbo(_path_hi, _vboHi);
    _makeVbo(_path_md, _vboMd);
    _makeVbo(_path_lo, _vboLo);
    _makeVbo(_path_xlo, _vboXLo);

    _pointDataDirty = false;
    _isSetup = true;
}

QVector<QVector4D>
TrackLayer::_buildPointData(const Path &path)
{
    QVector<QVector4D> out;
    if (path.empty())
        return out;

    const RawTrackMetrics &m = rawMetrics();
    const int nRaw = int(m.relTime.size());
    out.reserve(int(path.size()) + 2);

    bool bySpeed = (_colourConfig.mode == TrackColourMode::BySpeed);
    bool bySlope = (_colourConfig.mode == TrackColourMode::BySlope);
    bool byEle   = (_colourConfig.mode == TrackColourMode::ByElevation);

    int prevRawIdx = 0;
    const int nPath = int(path.size());
    for (int i = 0; i < nPath; ++i) {
        float t = path[i].time;
        int rawIdx = 0;
        if (nRaw > 0) {
            auto it = std::lower_bound(m.relTime.constBegin(),
                                       m.relTime.constEnd(), t);
            rawIdx = int(it - m.relTime.constBegin());
            if (rawIdx >= nRaw)
                rawIdx = nRaw - 1;
        }

        float maxStepMeters = 0.0f;
        if (i > 0 && nRaw > 0) {
            int startK = std::max(1, prevRawIdx + 1);
            int endK = std::min(rawIdx, nRaw - 1);
            for (int k = startK; k <= endK; ++k) {
                if (_colourConfig.breakOnTrackSegment && _track &&
                    k < _track->points.size() && _track->points[k].segmentBreak) {
                    maxStepMeters = std::max(maxStepMeters,
                                             float(_colourConfig.gapThresholdMeters + 1000.0));
                }
                maxStepMeters = std::max(maxStepMeters, m.stepDistMeters[k]);
            }
        }
        prevRawIdx = rawIdx;

        QColor col = QColor::fromRgbF(_trackColor.r, _trackColor.g,
                                      _trackColor.b, _trackColor.a);
        if (nRaw > 0 && (bySpeed || bySlope || byEle)) {
            double val = 0.0;
            bool valid = false;
            if (bySpeed) {
                val = double(m.speedKmh[rawIdx]);
                valid = m.hasSpeed[rawIdx];
            } else if (bySlope) {
                val = double(m.slopePct[rawIdx]);
                valid = m.hasSlope[rawIdx];
            } else {
                val = double(m.eleMeters[rawIdx]);
                valid = m.hasEle[rawIdx];
            }
            col = TrackColourEngine::colourForMetricValue(
                val, valid, _colourConfig, _percentiles, _colourConfig.mode);
        }

        QVector4D item(float(col.redF()),
                       float(col.greenF()),
                       float(col.blueF()),
                       maxStepMeters);
        if (i == 0) {
            out.append(QVector4D(item.x(), item.y(), item.z(), 0.0f));
        }
        out.append(item);
        if (i == nPath - 1) {
            out.append(QVector4D(item.x(), item.y(), item.z(), 0.0f));
        }
    }

    return out;
}

void
TrackLayer::_makeVbo(const Path &path, PathMesh &mesh)
{
    if (path.size() < 2) {
        mesh.numVerts = 0;
        return;
    }

    std::vector<Vec3f> verts;
    verts.reserve(size_t(path.size()) + 2);
    verts.push_back(Vec3f(float(path.front().pos.x),
                          float(path.front().pos.y),
                          path.front().time));
    for (const PathPoint &pt : path)
        verts.push_back(Vec3f(float(pt.pos.x), float(pt.pos.y), pt.time));
    verts.push_back(Vec3f(float(path.back().pos.x),
                          float(path.back().pos.y),
                          path.back().time));

    QVector<QVector4D> ptData = _buildPointData(path);
    mesh.numVerts = int(verts.size());

    mesh.vao.create();
    mesh.vao.bind();

    mesh.vbo.create();
    mesh.vbo.bind();
    mesh.vbo.setUsagePattern(QOpenGLBuffer::StaticDraw);
    mesh.vbo.allocate(verts.data(), int(verts.size() * sizeof(Vec3f)));
    QOpenGLFunctions_4_1_Core *f = GLUtil::gl();
    f->glEnableVertexAttribArray(0);
    f->glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vec3f), nullptr);

    mesh.pointData.create();
    mesh.pointData.bind();
    mesh.pointData.setUsagePattern(QOpenGLBuffer::DynamicDraw);
    mesh.pointData.allocate(ptData.constData(),
                            ptData.size() * int(sizeof(QVector4D)));
    f->glEnableVertexAttribArray(1);
    f->glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(QVector4D), nullptr);

    mesh.vao.release();
}

void
TrackLayer::_refreshPointDataBuffers()
{
    auto updateMesh = [this](const Path &path, PathMesh &mesh) {
        if (path.size() < 2 || !mesh.pointData.isCreated())
            return;
        QVector<QVector4D> ptData = _buildPointData(path);
        mesh.pointData.bind();
        mesh.pointData.allocate(ptData.constData(),
                                ptData.size() * int(sizeof(QVector4D)));
        mesh.pointData.release();
    };
    updateMesh(_path_hi, _vboHi);
    updateMesh(_path_md, _vboMd);
    updateMesh(_path_lo, _vboLo);
    updateMesh(_path_xlo, _vboXLo);
}

bool
TrackLayer::_hasGapInTimeSpan(float tStart, float tEnd) const
{
    if (!_colourConfig.gapFilterEnabled && !_colourConfig.breakOnTrackSegment)
        return false;
    if (!_rawMetricsComputed)
        return false;
    const auto &rt = _rawMetrics.relTime;
    if (rt.isEmpty())
        return false;
    auto it1 = std::lower_bound(rt.constBegin(), rt.constEnd(), tStart);
    auto it2 = std::lower_bound(rt.constBegin(), rt.constEnd(), tEnd);
    int i1 = std::min(int(it1 - rt.constBegin()), int(rt.size()) - 1);
    int i2 = std::min(int(it2 - rt.constBegin()), int(rt.size()) - 1);
    for (int k = i1 + 1; k <= i2; ++k) {
        if (_rawMetrics.isGap[k])
            return true;
    }
    return false;
}

bool
TrackLayer::_findTime(const Path &path,
                      float time,
                      Path::const_iterator *it) const
{
    if (path.empty() || time < path.front().time || time > path.back().time)
        return false;
    auto found = std::lower_bound(
        path.begin(), path.end(), time,
        [](const PathPoint &pt, float t) { return pt.time < t; });
    if (found == path.end())
        return false;
    if (found != path.begin() && found->time > time)
        --found;
    *it = found;
    return true;
}

bool
TrackLayer::activeParticlePosition(double mapSeconds,
                                   MapPoint *outWorldPos,
                                   float *outDirX,
                                   bool skipGaps) const
{
    if (!_projected || !_visible || _path_hi.size() < 2)
        return false;

    const float offset = _timeOfDayMode ? _timeOffsetSeconds : 0.0f;
    float t = float(mapSeconds) - offset;
    Path::const_iterator it;
    if (!_findTime(_path_hi, t, &it))
        return false;

    auto nextIt = it + 1;
    MapPoint relPos = it->pos;
    float dirX = 1.0f;
    if (nextIt != _path_hi.end()) {
        if (skipGaps && _hasGapInTimeSpan(it->time, nextIt->time))
            return false;

        double dx = nextIt->pos.x - it->pos.x;
        if (std::abs(dx) > 0.5)
            dirX = (dx >= 0.0) ? 1.0f : -1.0f;

        float span = nextIt->time - it->time;
        float frac = (span > 1e-5f) ? std::clamp((t - it->time) / span, 0.0f, 1.0f) : 0.0f;
        relPos = glm::mix(it->pos, nextIt->pos, double(frac));
    } else if (skipGaps && it != _path_hi.begin() &&
               _hasGapInTimeSpan((it - 1)->time, it->time)) {
        return false;
    }

    if (outWorldPos)
        *outWorldPos = _positionOffset + relPos;
    if (outDirX)
        *outDirX = dirX;
    return true;
}

void
TrackLayer::_drawWaypoints(const ViewCtx &viewCtx, const TimeCtx &timeCtx)
{
    if (_projectedWaypoints.isEmpty() ||
        GLUtil::waypointMarkerType() == GLUtil::WaypointMarkerType::None)
    {
        return;
    }

    const BoundingBox &vp = viewCtx.getBoundingBox();
    double pad = viewCtx.getResolution() * 32.0 * double(GLUtil::waypointSizeScale());
    if (_bounds.valid() && vp.valid()) {
        if (_bounds.lowerRight.x < vp.upperLeft.x - pad ||
            _bounds.upperLeft.x > vp.lowerRight.x + pad ||
            _bounds.upperLeft.y < vp.lowerRight.y - pad ||
            _bounds.lowerRight.y > vp.upperLeft.y + pad) {
            return;
        }
    }

    const bool syncToPlayback = GLUtil::waypointSyncToPlayback();
    const bool fadeWithComet = GLUtil::waypointFadeWithComet();
    const double fadeSec = cometFadeSeconds();
    const double mapSec = timeCtx.getMapSeconds();
    const bool standalone = isWaypointOnly();
    const bool selected = viewCtx.isSelected(id());

    QVector4D baseCol = selected
        ? (_whiteBg ? QVector4D(0.12f, 0.12f, 0.12f, 1.f)
                    : QVector4D(1.f, 1.f, 1.f, 1.f))
        : QVector4D(_trackColor.r, _trackColor.g, _trackColor.b, 1.f);

    float radius = float(viewCtx.getResolution() * (selected ? 7.5 : 6.0));

    for (const ProjectedWaypoint &pw : _projectedWaypoints) {
        double appearTime = 0.0;
        if (standalone) {
            if (syncToPlayback && _hasLoadedTrackSiblings && !pw.hasMatchedTrackTime)
                continue;
            if (_timeOfDayMode)
                appearTime = pw.hasTime ? double(pw.localTodSeconds) : 0.0;
            else
                appearTime = pw.hasMatchedTrackTime ? double(pw.matchedRelTime) : 0.0;
        } else {
            appearTime = double(pw.relTime) + (_timeOfDayMode ? double(_timeOffsetSeconds) : 0.0);
        }

        if (syncToPlayback && mapSec < appearTime)
            continue;

        float alpha = 1.0f;
        if (fadeWithComet && syncToPlayback && fadeSec > 0.0) {
            double age = mapSec - appearTime;
            if (age >= fadeSec)
                continue;
            if (age > 0.0) {
                double k = std::clamp(1.0 - age / fadeSec, 0.0, 1.0);
                alpha = float(k * k);
            }
        }

        if (vp.valid()) {
            if (pw.worldPos.x < vp.upperLeft.x - pad ||
                pw.worldPos.x > vp.lowerRight.x + pad ||
                pw.worldPos.y > vp.upperLeft.y + pad ||
                pw.worldPos.y < vp.lowerRight.y - pad) {
                continue;
            }
        }

        QVector4D col(baseCol.x(), baseCol.y(), baseCol.z(), alpha);
        if (GLUtil::inWaypointBatch()) {
            GLUtil::queueWaypoint(pw.worldPos.x, pw.worldPos.y, radius, col, pw.emoji);
        } else {
            MapPoint w2c = viewCtx.getWorldToCamera() + pw.worldPos;
            QMatrix4x4 mvp = viewCtx.getProjection();
            mvp.translate(float(w2c.x), float(w2c.y), 0.f);
            GLUtil::drawCircle(mvp, col, radius, true);
        }
    }
}

void
TrackLayer::_drawParticle(const ViewCtx &viewCtx, const TimeCtx &timeCtx)
{
    MapPoint worldPos;
    float dirX = 1.0f;
    if (!activeParticlePosition(timeCtx.getMapSeconds(), &worldPos, &dirX,
                                _colourConfig.hideParticlesInGaps))
    {
        return;
    }

    const BoundingBox &vp = viewCtx.getBoundingBox();
    if (vp.valid()) {
        double pad = viewCtx.getResolution() * 16.0;
        if (worldPos.x < vp.upperLeft.x - pad || worldPos.x > vp.lowerRight.x + pad ||
            worldPos.y > vp.upperLeft.y + pad || worldPos.y < vp.lowerRight.y - pad) {
            return;
        }
    }

    bool selected = viewCtx.isSelected(id());
    QVector4D pColor = _whiteBg ? QVector4D(0.12f, 0.12f, 0.12f, 1.f)
                                : QVector4D(1.f, 1.f, 1.f, 1.f);
    if (!selected && _colourConfig.mode == TrackColourMode::OneColourPerTrack)
        pColor = QVector4D(_trackColor.r, _trackColor.g, _trackColor.b, 1.f);

    float radius = float(viewCtx.getResolution() * (selected ? 8.0 : 5.0));
    if (GLUtil::inCircleBatch()) {
        GLUtil::queueCircle(worldPos.x, worldPos.y, radius, pColor, dirX);
    } else {
        MapPoint w2c = viewCtx.getWorldToCamera() + worldPos;
        QMatrix4x4 mvp = viewCtx.getProjection();
        mvp.translate(float(w2c.x), float(w2c.y), 0.f);
        GLUtil::drawCircle(mvp, pColor, radius, true);
    }
}
