#ifndef GUI_TIMELINEWIDGET_H
#define GUI_TIMELINEWIDGET_H

#include <QScrollArea>
#include <QTreeWidgetItem>
#include <QTimer>
#include <QTime>
#include <QScopedPointer>
#include "util/Signaler.h"
#include "core/Project.h"
#include "core/CameraInfo.h"
#include "core/AbstractCursor.h"
#include "core/Animator.h"
#include "core/TimeLineEvent.h"
#include "ctrl/TimeLineEditor.h"
#include "gui/theme/TimeLine.h"
#include "gui/TimeLineEditorWidget.h"
#include "gui/ViaPoint.h"
#include "gui/GUIResources.h"

class QContextMenuEvent;

namespace gui {

class TimeLineWidget: public QScrollArea {
    Q_OBJECT

public:
    // typedef std::function<void(const core::TimeInfo&)> PlayBackFunc;

    TimeLineWidget(GUIResources& aResources, ViaPoint& aViaPoint, core::Animator& aAnimator, QWidget* aParent);

    void setProject(core::Project* aProject);
    void updateLines(QTreeWidgetItem* aTopNode);
    void setPlayBackActivity(bool aIsActive);
    void setPlayBackLoop(bool aDoesLoop);
    void setFrame(core::Frame aFrame);
    void beginQuickFlip();
    void updateQuickFlip(int aPixelOffset);
    void endQuickFlip();
    void setOnionSkinSettings(const OnionSkinSettings& aSettings);
    void toggleExtremeMarker();
    void clearExtremeMarkers();
    void navigateToPreviousExtreme();
    void navigateToNextExtreme();
    void jumpToStart();
    void jumpToEnd();
    core::Frame currentFrame() const;
    int maxFrame() const;
    void stepFrame(bool aForward);
    int zoomValue() const;
    void setZoomValue(int aValue);
    void setCurrentFrameLabelVisible(bool aVisible);

    util::Signaler<void()> onCursorUpdated;
    util::Signaler<void()> onFrameUpdated;
    util::Signaler<void()> onTimeFormatChanged;
    util::Signaler<void(bool)> onPlayBackStateChanged;
    util::Signaler<void(const OnionSkinSettings&)> onOnionSkinSettingsChanged;
    util::Signaler<void(int)> onZoomChanged;


public:
    void onTreeViewUpdated(QTreeWidgetItem* aTopNode);
    void onScrollUpdated(int aValue);
    void onSelectionChanged(core::ObjectNode* aRepresent);
    void onProjectAttributeUpdated();
    void triggerOnTimeFormatChanged();

private:
    virtual bool eventFilter(QObject* aObject, QEvent* aEvent);
    virtual void mouseMoveEvent(QMouseEvent* aEvent);
    virtual void mousePressEvent(QMouseEvent* aEvent);
    virtual void mouseReleaseEvent(QMouseEvent* aEvent);
    virtual void mouseDoubleClickEvent(QMouseEvent* aEvent);
    virtual void wheelEvent(QWheelEvent* aEvent);
    virtual void resizeEvent(QResizeEvent* aEvent);
    virtual void scrollContentsBy(int aDx, int aDy);

    int getFps() const;
    double getOneFrameTime() const;
    QPoint viewportTransform() const;
    void setScrollBarValue(const QPoint& aViewportTransform);
    void updateCamera();
    void updateCursor(const core::AbstractCursor& aCursor);
    void zoomAt(int aDelta, int aCursorX);
    void updateWheel(QWheelEvent* aEvent, int aCursorX);
    void onPlayBackUpdated();
    void navigateToExtreme(bool aNext);
    void onThemeUpdated(theme::Theme&);
    void onScrollBarSizeChanged();
    int navigationStartFrame() const;
    int navigationEndFrame() const;

    GUIResources& mGUIResources;
    util::LinkPointer<core::Project> mProject;
    core::Animator& mAnimator;
    TimeLineEditorWidget* mInner;
    core::CameraInfo mCameraInfo;
    core::AbstractCursor mAbstractCursor;
    int mVerticalScrollValue;
    int mHorizontalScrollValue;
    QWidget* mRulerWidget;
    bool mSpacePressed;
    bool mPanningHorizontalScrollBar;
    int mPanStartX;
    int mPanStartSliderLeft;
    int mPanStartScrollValue;
    int mPanSliderTravel;

    // for animation
    QTimer mTimer;
    QElapsedTimer mElapsed;
    core::Frame mBeginFrame;
    core::Frame mLastFrame;
    core::Frame mQuickFlipStartFrame;
    bool mIsQuickFlipping;
    bool mDoesLoop;
    TimeLineBoundarySettings mBoundarySettings;
};

} // namespace gui

#endif // GUI_TIMELINEWIDGET_H
