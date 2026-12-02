/*
 * NIST-developed software is provided by NIST as a public service. You may use,
 * copy and distribute copies of the software in any medium, provided that you
 * keep intact this entire notice. You may improve,modify and create derivative
 * works of the software or any portion of the software, and you may copy and
 * distribute such modifications or works. Modified works should carry a notice
 * stating that you changed the software and should note the date and nature of
 * any such change. Please explicitly acknowledge the National Institute of
 * Standards and Technology as the source of the software.
 *
 * NIST-developed software is expressly provided "AS IS." NIST MAKES NO
 * WARRANTY OF ANY KIND, EXPRESS, IMPLIED, IN FACT OR ARISING BY OPERATION OF
 * LAW, INCLUDING, WITHOUT LIMITATION, THE IMPLIED WARRANTY OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, NON-INFRINGEMENT
 * AND DATA ACCURACY. NIST NEITHER REPRESENTS NOR WARRANTS THAT THE
 * OPERATION OF THE SOFTWARE WILL BE UNINTERRUPTED OR ERROR-FREE, OR THAT
 * ANY DEFECTS WILL BE CORRECTED. NIST DOES NOT WARRANT OR MAKE ANY
 * REPRESENTATIONS REGARDING THE USE OF THE SOFTWARE OR THE RESULTS THEREOF,
 * INCLUDING BUT NOT LIMITED TO THE CORRECTNESS, ACCURACY, RELIABILITY,
 * OR USEFULNESS OF THE SOFTWARE.
 *
 * You are solely responsible for determining the appropriateness of using and
 * distributing the software and you assume all risks associated with its use,
 * including but not limited to the risks and costs of program errors,
 * compliance with applicable laws, damage to or loss of data, programs or
 * equipment, and the unavailability or interruption of operation. This
 * software is not intended to be used in any situation where a failure could
 * cause risk of injury or damage to property. The software developed by NIST
 * employees is not subject to copyright protection within the United States.
 *
 * Author: Evan Black <evan.black@nist.gov>
 */

#include "MainWindow.h"
#include "LoadWorker.h"
#include "about/AboutDialog.h"
#include "src/conversion.h"
#include "src/window/util/file-operations.h"
#include <QAction>
#include <QDockWidget>
#include <QFileDialog>
#include <QMessageBox>
#include <QObject>
#include <cstdlib>
#include <iostream>
#include <parser/file-parser.h>
#include <parser/model.h>
#include <project.h>

namespace {
/**
 * Adds an ampersand to the beginning of
 * the text of a QAction, so
 * it may be accessed by keyboard
 *
 * @param action The action to modify
 */
void addAmpersand(QAction &action) {
  action.setText("&" + action.text());
}
} // namespace

namespace netsimulyzer {

MainWindow::MainWindow() : QMainWindow() {
  ui.setupUi(this);
  setWindowTitle(NETSIMULYZER_APPLICATION_NAME);
  setCentralWidget(&scene);

  ui.actionLockWidgets->setChecked(settings.get<bool>(SettingsManager::Key::WindowWidgetsLocked).value());
  setDockWidgetFeatures();

  // Remember to add show/hide actions & adjust titles below
  ui.nodesDock->setWidget(&nodeWidget);
  ui.logDock->setWidget(&logWidget);

  if (settings.get<bool>(SettingsManager::Key::WindowUseNewUi).value())
    ui.playbackDock->setWidget(&playbackQuick);
  else
    ui.playbackDock->setWidget(&playbackWidget);

  defaultSate = saveState();

  if (const auto state = settings.get<QByteArray>(SettingsManager::Key::MainWindowState))
    restoreState(*state, stateVersion);
  if (const auto geometry = settings.get<QByteArray>(Setting::MainWindowGeometry))
    restoreGeometry(geometry.value());

  loadWorker.moveToThread(&loadThread);
  QObject::connect(this, &MainWindow::startLoading, &loadWorker, &LoadWorker::load);
  QObject::connect(&loadWorker, &LoadWorker::fileLoaded, this, &MainWindow::finishLoading);
  QObject::connect(&loadWorker, &LoadWorker::error, this, &MainWindow::errorLoading);
  loadThread.start();

  // Add Ampersands to toggle actions
  // allowing them to be accessed by keyboard
  addAmpersand(*ui.nodesDock->toggleViewAction());
  addAmpersand(*ui.logDock->toggleViewAction());
  addAmpersand(*ui.playbackDock->toggleViewAction());

  ui.menuWindow->addAction(ui.nodesDock->toggleViewAction());
  ui.menuWindow->addAction(ui.logDock->toggleViewAction());
  ui.menuWindow->addAction(ui.playbackDock->toggleViewAction());

  firstPersonCameraAction.setCheckable(true);
  arcBallCameraAction.setCheckable(true);

  const auto cameraMode = settings.get<SettingsManager::CameraType>(SettingsManager::Key::RenderCameraType).value();
  firstPersonCameraAction.setChecked(cameraMode == SettingsManager::CameraType::FirstPerson);
  arcBallCameraAction.setChecked(cameraMode == SettingsManager::CameraType::ArcBall);

  cameraGroup.addAction(&firstPersonCameraAction);
  cameraGroup.addAction(&arcBallCameraAction);
  ui.menuCamera->addAction(&firstPersonCameraAction);
  ui.menuCamera->addAction(&arcBallCameraAction);

  QObject::connect(&cameraGroup, &QActionGroup::triggered, [this](const QAction *action) {
    SettingsManager::CameraType type;
    if (action == &firstPersonCameraAction)
      type = SettingsManager::CameraType::FirstPerson;
    else
      type = SettingsManager::CameraType::ArcBall;
    scene.setCameraType(type);
    settings.set(SettingsManager::Key::RenderCameraType, type);
  });

  // For somewhat permanent messages (a message with no timeout)
  // We need to use a widget in the status bar.
  // Note: This message can still be temporarily overwritten,
  // should we choose to do so
  ui.statusbar->insertWidget(0, &statusLabel);

  QObject::connect(&scene, &SceneWidget::timeChanged, this, &MainWindow::timeChanged);
  QObject::connect(&scene, &SceneWidget::timeChanged, &charts, &ChartManager::timeChanged);
  QObject::connect(&scene, &SceneWidget::timeChanged, &logWidget, &ScenarioLogWidget::timeChanged);

  if (settings.get<bool>(SettingsManager::Key::WindowUseNewUi).value()) {
    // Playback Quick
    QObject::connect(&scene, &SceneWidget::timeChanged,
                     [this](parser::nanoseconds time, parser::nanoseconds /* increment */) {
                       playbackQuick.setTime(time);
                     });

    QObject::connect(ui.actionPlayPause, &QAction::triggered, [this]() {
      if (playbackQuick.isPlaying()) {
        playbackQuick.setPaused();
        scene.pause();
        return;
      }

      playbackQuick.setPlaying();
      scene.play();
    });

    QObject::connect(&playbackQuick, &PlaybackQuick::play, &scene, &SceneWidget::play);
    QObject::connect(&playbackQuick, &PlaybackQuick::pause, &scene, &SceneWidget::pause);
    // Playback widget value is above user preference in priority
    QObject::connect(&playbackQuick, &PlaybackQuick::timeStepChanged, &scene, &SceneWidget::setTimeStep);

    QObject::connect(&playbackQuick, &PlaybackQuick::timeSet, &scene, &SceneWidget::setTime);

    QObject::connect(&scene, &SceneWidget::paused, &playbackQuick, &PlaybackQuick::setPaused);
    QObject::connect(&scene, &SceneWidget::playing, &playbackQuick, &PlaybackQuick::setPlaying);
  } else {
    // Playback Widget
    QObject::connect(&scene, &SceneWidget::timeChanged,
                     [this](parser::nanoseconds time, parser::nanoseconds /* increment */) {
                       playbackWidget.setTime(time);
                     });

    QObject::connect(ui.actionPlayPause, &QAction::triggered, [this]() {
      if (playbackWidget.isPlaying()) {
        playbackWidget.setPaused();
        scene.pause();
        return;
      }

      playbackWidget.setPlaying();
      scene.play();
    });

    QObject::connect(&playbackWidget, &PlaybackWidget::play, &scene, &SceneWidget::play);
    QObject::connect(&playbackWidget, &PlaybackWidget::pause, &scene, &SceneWidget::pause);
    // Playback widget value is above user preference in priority
    QObject::connect(&playbackWidget, &PlaybackWidget::timeStepChanged, &scene, &SceneWidget::setTimeStep);

    QObject::connect(&playbackWidget, &PlaybackWidget::timeSet, &scene, &SceneWidget::setTime);

    QObject::connect(&scene, &SceneWidget::paused, &playbackWidget, &PlaybackWidget::setPaused);
    QObject::connect(&scene, &SceneWidget::playing, &playbackWidget, &PlaybackWidget::setPlaying);
  }

  QObject::connect(&nodeWidget, &NodeWidget::focusNode, &scene, &SceneWidget::focusNode);
  QObject::connect(&nodeWidget, &NodeWidget::describeNode, [this](const unsigned int nodeId) {
    detailManager.spawnWidget(this, scene.getNode(nodeId));
  });

  QObject::connect(&scene, &SceneWidget::spawnNodeDetailWidget, [this](const unsigned int nodeId) {
    detailManager.spawnWidget(this, scene.getNode(nodeId));
  });

  QObject::connect(&scene, &SceneWidget::nodesUpdated, &detailManager, &DetailManager::nodesUpdated);
  QObject::connect(&scene, &SceneWidget::nodesUpdated, [this]() {
    nodeWidget.nodesUpdated(scene.getNodes());
  });

  QObject::connect(ui.actionLoad, &QAction::triggered, this, &MainWindow::load);

  QObject::connect(ui.actionPreviewModel, &QAction::triggered, [this]() {
    scene.previewModel(getModelFile(this));
  });

  QObject::connect(ui.actionSettings, &QAction::triggered, [this]() {
    scene.pause();
    settingsDialog.loadSettings();
    settingsDialog.show();
  });

  QObject::connect(&settingsDialog, &SettingsDialog::moveSpeedChanged, &scene, &SceneWidget::setCameraMoveSpeed);

  QObject::connect(&settingsDialog, &SettingsDialog::keyboardTurnSpeedChanged, [this](float value) {
    scene.getCamera().setTurnSpeed(value);
    scene.getArcCamera().keyboardTurnSpeed = value;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::mouseTurnSpeedChanged, [this](float value) {
    scene.getCamera().setMouseTurnSpeed(value);
    scene.getArcCamera().mouseTurnSpeed = value;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::fieldOfViewChanged, [this](float value) {
    scene.getCamera().setFieldOfView(value);
    scene.getArcCamera().fieldOfView = value;
    scene.updatePerspective();
  });

  QObject::connect(&settingsDialog, &SettingsDialog::forwardKeyChanged, [this](int key) {
    scene.getCamera().setKeyForward(key);
    scene.getArcCamera().keyForward = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::backwardKeyChanged, [this](int key) {
    scene.getCamera().setKeyBackward(key);
    scene.getArcCamera().keyBackward = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::leftKeyChanged, [this](int key) {
    scene.getCamera().setKeyLeft(key);
    scene.getArcCamera().keyLeft = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::rightKeyChanged, [this](int key) {
    scene.getCamera().setKeyRight(key);
    scene.getArcCamera().keyRight = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::turnLeftKeyChanged, [this](int key) {
    scene.getCamera().setKeyTurnLeft(key);
    scene.getArcCamera().keyTurnLeft = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::turnRightKeyChanged, [this](int key) {
    scene.getCamera().setKeyTurnRight(key);
    scene.getArcCamera().keyTurnRight = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::upKeyChanged, [this](int key) {
    scene.getCamera().setKeyUp(key);
    scene.getArcCamera().keyUp = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::downKeyChanged, [this](int key) {
    scene.getCamera().setKeyDown(key);
    scene.getArcCamera().keyDown = key;
  });

  QObject::connect(&settingsDialog, &SettingsDialog::chartSortOrderChanged, [this](int value) {
    charts.setSortOrder(SettingsManager::ChartDropdownSortOrderFromInt(value));
  });

  QObject::connect(&settingsDialog, &SettingsDialog::renderSkyboxChanged, [this](bool enable) {
    scene.setSkyboxRenderState(enable);
  });

  QObject::connect(&settingsDialog, &SettingsDialog::cameraTypeChanged, [this](const int value) {
    scene.setCameraType(SettingsManager::CameraTypeFromInt(value));
  });

  QObject::connect(&settingsDialog, &SettingsDialog::autoscaleMoveSpeedChanged, &scene,
                   &SceneWidget::setAutoscaleCameraMoveSpeed);

  QObject::connect(&settingsDialog, &SettingsDialog::renderFloorChanged, &scene, &SceneWidget::setFloorRenderState);

  QObject::connect(&settingsDialog, &SettingsDialog::backgroundColorChanged, &scene, &SceneWidget::setClearColor);

  QObject::connect(&settingsDialog, &SettingsDialog::buildingRenderModeChanged, [this](int mode) {
    scene.setBuildingRenderMode(SettingsManager::BuildingRenderModeFromInt(mode));
  });

  QObject::connect(&settingsDialog, &SettingsDialog::buildingRenderOutlinesChanged, &scene,
                   &SceneWidget::setBuildingRenderOutlines);
  QObject::connect(&settingsDialog, &SettingsDialog::renderGridChanged, &scene, &SceneWidget::setRenderGrid);
  QObject::connect(&settingsDialog, &SettingsDialog::gridStepSizeChanged, &scene, &SceneWidget::changeGridStepSize);

  QObject::connect(&settingsDialog, &SettingsDialog::renderTrailsChanged, [this](int value) {
    scene.setRenderTrails(SettingsManager::MotionTrailRenderModeFromInt((value)));
  });

  QObject::connect(&settingsDialog, &SettingsDialog::renderLabelsChanged, [this](int value) {
    scene.setRenderLabels(SettingsManager::LabelRenderModeFromInt(value));
  });
  QObject::connect(&settingsDialog, &SettingsDialog::labelScaleChanged, &scene, &SceneWidget::setLabelScale);

  QObject::connect(&settingsDialog, &SettingsDialog::playKeyChanged, [this](int key) {
    ui.actionPlayPause->setShortcut(QKeySequence{key});
  });

  QObject::connect(&settingsDialog, &SettingsDialog::resourcePathChanged, &scene, &SceneWidget::setResourcePath);

  QObject::connect(ui.actionResetCameraPosition, &QAction::triggered, &scene, &SceneWidget::resetCamera);

  QObject::connect(ui.actionAbout, &QAction::triggered, [this]() {
    scene.pause();
    AboutDialog dialog{this};
    dialog.exec();
  });

  QObject::connect(ui.actionAddChart, &QAction::triggered, [this]() {
    charts.spawnWidget(this);
  });

  QObject::connect(ui.actionRemovCharts, &QAction::triggered, &charts, &ChartManager::clearWidgets);

  QObject::connect(ui.actionRestoreDefaultLayout, &QAction::triggered, [this] {
    restoreState(defaultSate);
  });

  QObject::connect(ui.actionLockWidgets, &QAction::triggered, this, &MainWindow::setDockWidgetFeatures);
}

MainWindow::~MainWindow() {
  loadThread.quit();
  // Make sure the thread has time to close before trying to destroy it
  loadThread.wait();
}

void MainWindow::timeChanged(parser::nanoseconds time, parser::nanoseconds /* increment */) {
  statusLabel.setText(toDisplayTime(time, SettingsManager::TimeUnit::Nanoseconds));
}

void MainWindow::load() {
  auto fileName = getScenarioFile(this);

  if (fileName.isEmpty())
    return;
  if (loading) {
    ui.statusbar->showMessage("Already loading scenario!", 10000);
    return;
  }
  loading = true;
  ui.actionLoad->setEnabled(false);
  statusLabel.setText("Loading scenario: " + fileName);
  scene.reset();
  nodeWidget.reset();
  detailManager.reset();

  if (settings.get<bool>(SettingsManager::Key::WindowUseNewUi).value())
    playbackQuick.reset();
  else
    playbackWidget.reset();

  charts.reset();
  emit startLoading(fileName);
}

void MainWindow::setDockWidgetFeatures() {
  using Feature = QDockWidget::DockWidgetFeature;
  const auto locked = ui.actionLockWidgets->isChecked();

  dockFeatures = locked ? Feature::DockWidgetClosable
                        : Feature::DockWidgetClosable | Feature::DockWidgetMovable | Feature::DockWidgetFloatable;

  ui.logDock->setFeatures(dockFeatures);
  ui.nodesDock->setFeatures(dockFeatures);
  ui.playbackDock->setFeatures(dockFeatures);

  charts.setDockFeatures(dockFeatures);
  detailManager.setDockFeatures(dockFeatures);

  settings.set(SettingsManager::Key::WindowWidgetsLocked, locked);
}

void MainWindow::finishLoading(const QString &fileName, unsigned long long milliseconds) {
  auto parser = loadWorker.getParser();
  const auto &config = parser.getConfiguration();
  scene.setConfiguration(config);

  playbackWidget.setMaxTime(config.endTime);
  playbackQuick.setMaxTime(config.endTime);

  const auto timeStep = config.timeStep.value_or(
      settings.get<parser::nanoseconds>(SettingsManager::Key::PlaybackTimeStepPreference).value());
  scene.setTimeStep(timeStep);

  using TimeUnit = SettingsManager::TimeUnit;
  TimeUnit granularity = TimeUnit::Milliseconds;
  const auto timeUnitPreference = settings.get<TimeUnit>(SettingsManager::Key::PlaybackTimeStepUnit,
                                                         SettingsManager::RetrieveMode::DisallowDefault);
  if (config.granularity) {
    if (config.granularity.value() == "milliseconds")
      granularity = TimeUnit::Milliseconds;
    else if (config.granularity.value() == "microseconds")
      granularity = TimeUnit::Microseconds;
    else if (config.granularity.value() == "nanoseconds")
      granularity = TimeUnit::Nanoseconds;
    else
      std::clog << "Warning: unrecognised granularity: '" << config.granularity.value() << " ', ignoring\n ";
  } else if (timeUnitPreference) {
    granularity = timeUnitPreference.value();
  } else if (config.timeStep) { // Try and extrapolate a granularity from the size of the time step
    if (timeStep > 1'000'000)
      granularity = TimeUnit::Milliseconds;
    else if (timeStep > 1'000)
      granularity = TimeUnit::Microseconds;
    else
      granularity = TimeUnit::Nanoseconds;
  }

  if (settings.get<bool>(SettingsManager::Key::WindowUseNewUi).value())
    playbackQuick.setTimeStep(timeStep, granularity);
  else
    playbackWidget.setTimeStep(timeStep, granularity);
  // Nodes, Buildings, Decorations
  const auto &nodes = parser.getNodes();
  scene.add(parser.getAreas(), parser.getBuildings(), parser.getDecorations(), parser.getLinks(),
            parser.getLogicalLinks(), parser.getNodes());

  for (const auto &node : nodes) {
    nodeWidget.addNode(node);
  }

  // Charts
  charts.addSeries(parser.getXYSeries(), parser.getSeriesCollections(), parser.getCategoryValueSeries());

  // Log Streams
  logWidget.reset();
  const auto &logStreams = parser.getLogStreams();
  for (const auto &logStream : logStreams) {
    logWidget.addStream(logStream);
  }

  // Events
  const auto &sceneEvents = parser.getSceneEvents();
  scene.enqueueEvents(sceneEvents);

  const auto &chartEvents = parser.getChartsEvents();
  charts.enqueueEvents(chartEvents);

  const auto &logEvents = parser.getLogEvents();
  logWidget.enqueueEvents(logEvents);

  std::clog << "Scenario loaded in " << milliseconds << "ms\n";
  ui.statusbar->showMessage("Successfully loaded scenario: " + fileName + " in " + QString::number(milliseconds) + "ms",
                            10000);

  playbackWidget.enableControls();
  playbackQuick.enableControls();
  statusLabel.setText("Ready");
  loading = false;
  ui.actionLoad->setEnabled(true);
}

void MainWindow::errorLoading(const QString &message, unsigned long long offset) {
  QMessageBox::critical(this, "Parsing Error", message + " at: " + QString::number(offset) + " characters");

  statusLabel.setText("Error loading scenario");
  loading = false;
  ui.actionLoad->setEnabled(true);
}

void MainWindow::closeEvent(QCloseEvent *event) {
  detailManager.clearWidgets();
  settings.set(SettingsManager::Key::MainWindowState, saveState(stateVersion));
  settings.set(SettingsManager::Key::MainWindowGeometry, saveGeometry());
  QMainWindow::closeEvent(event);
}

} // namespace netsimulyzer
