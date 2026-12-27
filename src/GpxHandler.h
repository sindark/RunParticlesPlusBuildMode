#ifndef GPXHANDLER_H
#define GPXHANDLER_H

#include <QFile>
#include <QString>
#include <QList>
#include <vector>

#include "Types.h"

using namespace std;

class GpxHandler
{

public:

    GpxHandler(QList<Track*>*, bool waypointsOnly = false);
    
    /* stream reader parser */
    bool parse(QFile *gpxFile);
    
    QString getError() const { return _error; };
    
protected:
    
    QList<Track*> *_tracks;
    bool _waypointsOnly;
    int _trkSegCount;
    bool _markSegmentBreak;
    
    TrackPoint _currentPoint;
    Waypoint _currentWaypoint;
    QList<Waypoint> _parsedWaypoints;
    
    Track *_currentTrack;
    
    QString _error;
    
    int _depth;
    
    bool _inPoint, _inWaypoint, _foundLat, _foundLon, _foundTime;

};

#endif
