#pragma once
#include <DockManager.h>
#include <QDialog>
#include <QMainWindow>
#include <QMutex>
#include <QThread>
#include <QTimer>

class ImageViewer;
class FrameTask;
class QNetworkAccessManager;
class QStackedWidget;
class TimelineWidget;
class Scene;
class QLabel;
class QSpinBox;
class QDoubleSpinBox;
class NewMainWindow;
class RenderWindow;
class Element;

struct SavedFrame {
    uint32_t *values;
    uint64_t id;
    int width;
    int height;
};

class FramePreviewThread : public QThread {
    Q_OBJECT
  public:
    explicit FramePreviewThread(QObject *parent = nullptr) : QThread(parent) {}
    NewMainWindow *window{nullptr};
    std::atomic<bool> stayAlive{true};

  protected:
    void run() override;
  signals:
    void taskDone(FrameTask *task);
};

class VideoSettingsDialog : public QDialog {
    Q_OBJECT
  public:
    explicit VideoSettingsDialog(Scene *scene, QWidget *parent = nullptr);
    Scene *scene;

  private slots:
    void save();
    void updateDurationFrames();

  private:
    QSpinBox *width;
    QSpinBox *height;
    QDoubleSpinBox *frameRate;
    QDoubleSpinBox *duration;
    QLabel *durationFramesLabel;
};

class NewMainWindow : public QMainWindow {
  public:
    static NewMainWindow *instance();

    NewMainWindow(const QString &dataPath);
    ~NewMainWindow();

    QToolBar *toolBar;
    QMenu *editMenu;
    QMenu *videoMenu;
    QMenu *viewMenu;
    QAction *controlSelect;
    QAction *controlRectangle;
    QAction *controlEllipse;
    QAction *controlText;
    QAction *controlPen;
    QAction *controlImport;

    QStatusBar *statusBar;

    QAction *saveAction;
    QAction *saveAsAction;

    QAction *playbackAction;
    QAction *copyAction;
    QAction *pasteAction;
    QAction *duplicateAction;
    QAction *deleteAction;
    QAction *groupAction;
    QAction *ungroupAction;
    QMenu *addKeyframesMenu;
    QAction *addKeyframesPositionAction;
    QAction *addKeyframesScaleAction;
    QAction *addKeyframesRotationAction;
    QAction *addKeyframesOpacityAction;

    QAction *renderAction;
    RenderWindow *renderWindow{nullptr};

    ImageViewer *scenePreviewWidget;

    void loadDefaultFont();
    void createThread();
    void controlsUpdated();
    void sceneRectPicked(QString id, QRect rect);
    void updatePreview();
    void rerender(bool onlyCurrentFrame);
    void elementAdded(Element *element, int index);
    void elementUpdated(Element *element);
    void elementOrderChanged();
    void frameChanged(int frame);
    bool createTask(int frame);
    void taskCompleted(FrameTask *task);
    void elementSelectionChanged(QList<Element *> elements);
    void deleteTriggered();
    void invalidateAndRerender();
    void invalidateAndRerender_afterDelay();
    void playbackStateChanged(bool playing);
    void openRenderWindow();
    bool saveSlot();
    bool saveAsSlot();
    bool save();
    void openSlot();
    void openVideoSettings();
    bool askSaveConfirmation();
    void addElementUndoable(Element *element);
    void copySlot();
    void pasteSlot();
    void duplicateSlot();
    void clipboardContentsChanged();
    void previousFrameSlot();
    void nextFrameSlot();
    void previousKeyframeSlot();
    void nextKeyframeSlot();
    void invalidateFrame(int frame);
    void saveLayout();
    void showWelcome(bool show);
    void newProjectNew(int width, int height, double frameRate,
                       int durationFrames);
    void newProject(int width, int height, double frameRate,
                    int durationFrames);
    void newSlot();
    void checkForUpdates();
    void notLatestVersion(QJsonObject obj);
    void welcomeOpenClicked(const QString &path, bool asTemplate);
    void groupSlot();
    void ungroupSlot();
    void aboutQt();
    void about();
    void openDocumentation();
    void importClicked();
    void openPlugins();
    void addKeyframesPosition();
    void addKeyframesScale();
    void addKeyframesRotation();
    void addKeyframesOpacity();

    QNetworkAccessManager *networkAccessManager;

    QString dataPath;

    QJsonDocument saveInto();
    void loadFile(const QString &filePath, bool asTemplate);
    bool loadFrom(const QJsonDocument &document);
    QString openFilePath;
    void setOpenFilePath(const QString &newPath);
    Element *loadElementFromJson(const QJsonObject &obj, int fileVersion);

    Scene *scene;

    std::unordered_map<int, SavedFrame> savedFrames;
    QSet<int> renderingFrames;
    QList<FrameTask *> inProgressTasks;

    uint64_t globalId{0};

    QStackedWidget *mainStackWidget;
    ads::CDockManager *dockManager{nullptr};
    ads::CDockWidget *propertiesDockWidget;

    QList<FramePreviewThread *> previewThreads;
    QList<FrameTask *> openTasks;
    QMutex openTasksMutex;

    TimelineWidget *timeline;

    QLabel *statusText;

    QTimer lastRenderDelayTimer;

  private:
    static NewMainWindow *_instance;

  protected:
    void showEvent(QShowEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    bool event(QEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;
};
