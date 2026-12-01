// Copyright (C) 2026 Esri.
// You may freely redistribute and use this sample code, with or
// without modification, provided you include the original copyright
// notice and use restrictions.
// See: https://resources.arcgis.com/en/sample-use-restrictions/
//
// Copyright (C) 2026 Qt Group.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include "MyMapApp.h"

#include "Map.h"
#include "MapTypes.h"
#include "MapQuickView.h"

// Step 0
#include "LocationDisplay.h"
#include "MapViewTypes.h"

// Step 1
#include "Graphic.h"
#include "GraphicListModel.h"
#include "GraphicsOverlay.h"
#include "GraphicsOverlayListModel.h"
#include "Location.h"
#include "Point.h"
#include "PolylineBuilder.h"
#include "SimpleLineSymbol.h"
#include "SpatialReference.h"
#include "SymbolTypes.h"

// Step 2
#include "ArcGISVectorTiledLayer.h"
#include "Basemap.h"
#include "Error.h"
#include "ExportVectorTilesJob.h"
#include "ExportVectorTilesParameters.h"
#include "ExportVectorTilesTask.h"
#include "GeometryEngine.h"
#include "LayerListModel.h"
#include "Polygon.h"

#include <QDir>
#include <QFuture>
#include <QStandardPaths>

// Step 3
#include "ItemResourceCache.h"
#include "VectorTileCache.h"


using namespace Esri::ArcGISRuntime;

namespace {
const QString offlineAppDataPath()
{
  // Returns the path to the offline data directory for the application.
  // Constructed at runtime so the application name is included in the path
    static const auto offlineAppDataLocation = QStandardPaths::writableLocation(
                                            QStandardPaths::AppDataLocation)
                                        + "/offlineData/";
    return offlineAppDataLocation;
}
} // namespace

MyMapApp::MyMapApp(QObject *parent /* = nullptr */)
    : QObject(parent)
    , m_map(new Map(this))
    , m_basemap(new Basemap(BasemapStyle::ArcGISTopographic, this))
{
  m_map->setBasemap(m_basemap);
  m_tempParent = std::make_unique<QObject>();
}

MyMapApp::~MyMapApp()
{
}

MapQuickView* MyMapApp::mapView() const
{
  return m_mapView;
}

// Set the view (created in QML)
void MyMapApp::setMapView(MapQuickView* mapView)
{
  if (!mapView || mapView == m_mapView)
  {
    return;
  }

  m_mapView = mapView;
  m_mapView->setMap(m_map);

  // Start the location display and center the map on the user
  m_mapView->locationDisplay()->start();
  m_mapView->locationDisplay()->setAutoPanMode(LocationDisplayAutoPanMode::Recenter);

  // Allow the user to rotate the map by pinching a touchscreen
  m_mapView->setRotationByPinchingEnabled(true);

  setupTracking();

  emit mapViewChanged();
}

// Step 1
void MyMapApp::setupTracking()
{
  // Create and add a GraphicsOverlay to display Graphics on the MapView
  GraphicsOverlay* graphicsOverlay = new GraphicsOverlay(this);
  m_mapView->graphicsOverlays()->append(graphicsOverlay);

  // Create and add a Graphic to show the user's path
  m_pathGraphic = new Graphic(this);
  m_pathGraphic->setSymbol(new SimpleLineSymbol(SimpleLineSymbolStyle::Solid, Qt::blue, 2, this));
  graphicsOverlay->graphics()->append(m_pathGraphic);

  // Create a PolylineBuilder to construct lines given a set of points
  m_lineBuilder = new PolylineBuilder(SpatialReference::wgs84(), this);

  // Whenever the user's location changes, update the line path if necessary and recenter the map
  connect(m_mapView->locationDisplay(), &LocationDisplay::locationChanged, this, [this](const Location& l)
  {
    if (!m_isTracking)
      return;

    m_mapView->locationDisplay()->setAutoPanMode(LocationDisplayAutoPanMode::CompassNavigation);

    m_lineBuilder->addPoint(l.position());
    m_pathGraphic->setGeometry(m_lineBuilder->toGeometry());
  });

}

// Step 2
void MyMapApp::createOfflineAreaFromExtent()
{
  // Export the first available ArcGISVectorTileLayers
  for (Layer* layer : *(m_basemap->baseLayers()))
  {
    if (ArcGISVectorTiledLayer* vectorTileLayer = dynamic_cast<ArcGISVectorTiledLayer*>(layer))
    {
      exportVectorTiles(vectorTileLayer);
      break;
    }
  }
}

// Step 2
void MyMapApp::exportVectorTiles(Esri::ArcGISRuntime::ArcGISVectorTiledLayer* vectorTileLayer)
{
  // Create a new export task from the layer's source url
  m_exportTask = new ExportVectorTilesTask(vectorTileLayer->url(), m_tempParent.get());

  // Create default parameters for the layer service
  // Normalize the central meridian in case the download area crosses the meridian
  m_exportTask->createDefaultExportVectorTilesParametersAsync(GeometryEngine::normalizeCentralMeridian(m_mapView->visibleArea()), m_mapView->mapScale()*0.1)
      .then(this, [this](const ExportVectorTilesParameters& defaultParams)
  {
    // Remove any existing offline files
    if (QDir().exists(offlineAppDataPath())) {
        qWarning() << "Offline data already exists at path" << offlineAppDataPath();
        return;
    }

    // Create the directory
    QDir().mkpath(offlineAppDataPath());

    const QString vtpkFileName = offlineAppDataPath() + "/vectorTiles.vtpk";
    const QString itemResourcesPath = offlineAppDataPath() + "/itemResources";

    // Create a Job object to manage the export
    m_exportJob = m_exportTask->exportVectorTiles(defaultParams, vtpkFileName, itemResourcesPath);

    // Monitor the download progress and update the UI every time it changes
    connect(m_exportJob, &Job::progressChanged, this, [this]()
    {
      m_downloadProgress = m_exportJob->progress();
      emit downloadProgressChanged();
    });

    // Display any errors in the console log
    connect(m_exportJob, &Job::errorOccurred, this, [](const Error& e){qWarning() << e.message() << e.additionalMessage();});

    // Once all async slots have been created, start the export
    m_exportJob->start();
  });
}

// Step 3
void MyMapApp::toggleOffline(bool offline)
{
  if (offline)
  {
    // Set the basemap to a null basemap
    // Use a unique pointer so it will get cleaned up when there are no references to it
    m_map->setBasemap(new Basemap(m_tempParent.get()));
    // Load the offline base layers from memory
    loadOfflineBasemaps();
  }
  else
  {
    // Set the map to the online basemap
    m_map->setBasemap(m_basemap);

    // Delete any offline objects by reseting the parent
    m_tempParent = std::make_unique<QObject>();
  }
}

// Step 3
void MyMapApp::loadOfflineBasemaps()
{
  // Check to see if any offline data exists
  if (QFile::exists(offlineAppDataPath() + "/vectorTiles.vtpk")) {
      // Create a VectorTileCache object from the offline data
      m_vectorTileCache = new VectorTileCache(offlineAppDataPath() + "/vectorTiles.vtpk",
                                              m_tempParent.get());

      // Check to see if any additional item resources exist and use them in the constructor if so
      if (QFile::exists(offlineAppDataPath() + "/itemResources")) {
          m_itemResourceCache = new ItemResourceCache(offlineAppDataPath() + "/itemResources",
                                                      m_tempParent.get());
          m_offlineLayer = new ArcGISVectorTiledLayer(m_vectorTileCache,
                                                      m_itemResourceCache,
                                                      m_tempParent.get());
      } else {
          m_offlineLayer = new ArcGISVectorTiledLayer(m_vectorTileCache, m_tempParent.get());
      }

      // Add the created ArcGISVectorTileLayer to the base layers
      m_map->basemap()->baseLayers()->append(m_offlineLayer);
  }
}

