#include "GpxHandler.h"
#include <time.h>

#include <QDateTime>
#include <QFileInfo>
#include <QtDebug>
#include <QXmlStreamReader>

#include <cmath>
#include <limits>

#include "TrackColourEngine.h"
#include "Util.h"

GpxHandler::GpxHandler(QList<Track*> *tracks) :
    _tracks(tracks),
    _trkSegCount(0),
    _markSegmentBreak(false),
    _currentTrack(NULL),
    _depth(0),
    _inPoint(false),
    _inWaypoint(false),
    _foundLat(false),
    _foundLon(false),
    _foundTime(false)
{
}

bool
GpxHandler::parse(QFile *gpxFile)
{
    _parsedWaypoints.clear();
    QXmlStreamReader xml(gpxFile);

    while (!xml.atEnd() && !xml.hasError()) {
        xml.readNext();
        QString name = xml.name().toString();
        if (xml.isStartElement()) {
            if (name == "wpt") {
                _inWaypoint = true;
                _currentWaypoint = Waypoint();
                _foundLat = false;
                _foundLon = false;
                bool ok = false;
                QXmlStreamAttributes attrs = xml.attributes();
                if (attrs.hasAttribute("lat")) {
                    _currentWaypoint.pos.y = attrs.value("lat").toString().toDouble(&ok);
                    _foundLat = ok;
                }
                if (attrs.hasAttribute("lon")) {
                    _currentWaypoint.pos.x = attrs.value("lon").toString().toDouble(&ok);
                    _foundLon = ok;
                }
            } else if (name == "trk") {
                if (_depth != 0) {
                    qWarning() << "Nested tracks at line " << xml.lineNumber()
                               << " column " << xml.columnNumber();
                }
                _currentTrack = new Track();
                _currentTrack->sport = "Unknown (gpx)";
                _tracks->append(_currentTrack);
                _trkSegCount = 0;
                _markSegmentBreak = false;
            } else if (name == "name") {
                if (_inWaypoint) {
                    _currentWaypoint.name = xml.readElementText().trimmed();
                } else if (_currentTrack && !_inPoint) {
                    _currentTrack->name = xml.readElementText();
                }
            } else if (name == "sym" && _inWaypoint) {
                _currentWaypoint.symbol = xml.readElementText().trimmed();
            } else if (name == "type" && _currentTrack && !_inPoint && !_inWaypoint) {
                QString sportText = xml.readElementText().trimmed();
                if (!sportText.isEmpty())
                    _currentTrack->sport = sportText;
            } else if (name == "trkseg") {
                _depth += 1;
                if (_trkSegCount > 0)
                    _markSegmentBreak = true;
                ++_trkSegCount;
            } else if (name == "trkpt") {
                _depth += 1;
                _currentPoint = TrackPoint();
                _currentPoint.segmentBreak = _markSegmentBreak;
                _markSegmentBreak = false;
                _foundLat = false;
                _foundLon = false;
                _foundTime = false;
                _inPoint = true;
                bool ok = false;
                QXmlStreamAttributes attrs = xml.attributes();
                if (attrs.hasAttribute("lat")) {
                    QString lat = attrs.value("lat").toString();
                    _currentPoint.pos.y = lat.toDouble(&ok);
                    if (ok) {
                        _foundLat = true;
                    } else {
                        qWarning() << "Invalid trk element latitude: '"
                                   << lat << "' at line " << xml.lineNumber()
                                   << " column " << xml.columnNumber();
                    }
                } else {
                    qWarning() << "trk element at line " << xml.lineNumber()
                               << " column " << xml.columnNumber()
                               << " was missing a latitude attribute";
                }

                if (attrs.hasAttribute("lon")) {
                    QString lon = attrs.value("lon").toString();
                    _currentPoint.pos.x = lon.toDouble(&ok);
                    if (ok) {
                        _foundLon = true;
                    } else {
                        qWarning() << "Invalid trk element longitude: '"
                                   << lon << "' at line " << xml.lineNumber()
                                   << " column " << xml.columnNumber();
                    }
                } else {
                    qWarning() << "trk element at line " << xml.lineNumber()
                               << " column " << xml.columnNumber()
                               << " was missing a longitude attribute";
                }
            } else if (name == "time") {
                if (_inWaypoint) {
                    QString timeText = xml.readElementText().trimmed();
                    QDateTime dt = QDateTime::fromString(timeText, Qt::ISODateWithMs);
                    if (!dt.isValid())
                        dt = QDateTime::fromString(timeText, Qt::ISODate);
                    if (dt.isValid()) {
                        _currentWaypoint.time = dt.toSecsSinceEpoch();
                        _currentWaypoint.hasTime = true;
                    }
                } else if (_inPoint) {
                    QByteArray theTime = xml.readElementText().toLocal8Bit();
                    _currentPoint.time = Util::parseTime(theTime.constData());
                    _foundTime = true;
                }
            } else if (name == "ele") {
                if (_inWaypoint) {
                    bool ok = false;
                    double eleVal = xml.readElementText().trimmed().toDouble(&ok);
                    if (ok) {
                        _currentWaypoint.ele = eleVal;
                        _currentWaypoint.hasEle = true;
                    }
                } else if (_inPoint) {
                    bool ok = false;
                    double eleVal = xml.readElementText().trimmed().toDouble(&ok);
                    if (ok) {
                        _currentPoint.ele = eleVal;
                        _currentPoint.hasEle = true;
                    }
                }
            }
        } else if (xml.isEndElement()) {
            if (name == "wpt") {
                if (_inWaypoint && _foundLat && _foundLon) {
                    _parsedWaypoints.push_back(_currentWaypoint);
                }
                _inWaypoint = false;
            } else if (name == "trk") {
                _depth -= 1;
                _currentTrack = NULL;
            } else if (name == "trkseg") {
                _depth -= 1;
            } else if (name == "trkpt") {
                _depth -= 1;
                if (_currentTrack && _inPoint && _foundLat && _foundLon
                    && _foundTime)
                {
                    /* push a copy of our point into the list */
                    _currentTrack->points.push_back(TrackPoint(_currentPoint));
                }
                _inPoint = false;
            }
        }
    }
    if (xml.hasError()) {
        _error = QString("Got an error at line %0 column %1: '%2'")
                     .arg(xml.lineNumber())
                     .arg(xml.columnNumber())
                     .arg(xml.errorString());
        qWarning() << _error;
        return false;
    }

    if (!_parsedWaypoints.isEmpty()) {
        if (_tracks->isEmpty()) {
            Track *wptTrack = new Track();
            QString baseName = QFileInfo(gpxFile->fileName()).completeBaseName();
            wptTrack->name = baseName.isEmpty() ? QString("Waypoints") : baseName;
            wptTrack->sport = "Waypoints";
            wptTrack->waypoints = _parsedWaypoints;
            _tracks->append(wptTrack);
        } else {
            QList<Waypoint> unmatchedWaypoints;
            for (const Waypoint &wpt : _parsedWaypoints) {
                Track *bestTrack = nullptr;
                if (wpt.hasTime) {
                    qint64 bestTimeDist = std::numeric_limits<qint64>::max();
                    for (Track *trk : *_tracks) {
                        if (!trk || trk->points.isEmpty())
                            continue;
                        qint64 t0 = trk->points.first().time;
                        qint64 t1 = trk->points.last().time;
                        if (wpt.time >= t0 - 300 && wpt.time <= t1 + 300) {
                            qint64 dt = 0;
                            if (wpt.time < t0) dt = t0 - wpt.time;
                            else if (wpt.time > t1) dt = wpt.time - t1;
                            if (dt < bestTimeDist) {
                                bestTimeDist = dt;
                                bestTrack = trk;
                            }
                        }
                    }
                    // Timestamped waypoints outside every track in this file are kept
                    // in a standalone waypoint layer so they can match their actual
                    // walk/ride GPX files by timestamp instead of snapping to an unrelated track.
                } else {
                    double bestMeters = std::numeric_limits<double>::infinity();
                    for (Track *trk : *_tracks) {
                        if (!trk || trk->points.isEmpty())
                            continue;
                        for (const TrackPoint &pt : trk->points) {
                            double d = TrackColourEngine::haversineMeters(wpt.pos, pt.pos);
                            if (d < bestMeters) {
                                bestMeters = d;
                                bestTrack = trk;
                            }
                        }
                    }
                }

                if (bestTrack)
                    bestTrack->waypoints.append(wpt);
                else
                    unmatchedWaypoints.append(wpt);
            }

            if (!unmatchedWaypoints.isEmpty()) {
                Track *wptTrack = new Track();
                QString baseName = QFileInfo(gpxFile->fileName()).completeBaseName();
                wptTrack->name = baseName.isEmpty()
                    ? QString("Waypoints")
                    : (baseName + QString(" (Waypoints)"));
                wptTrack->sport = "Waypoints";
                wptTrack->waypoints = unmatchedWaypoints;
                _tracks->append(wptTrack);
            }
        }
    }

    return true;
}
