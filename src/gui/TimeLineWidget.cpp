#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QScrollBar>
#include <QStyle>
#include <QStyleOptionSlider>
#include <QPainter>
#include <QContextMenuEvent>
#include <QMouseEvent>
#include <functional>
#include <utility>
#include "gui/TimeLineWidget.h"
#include "gui/PlayBackWidget.h"

namespace gui {
namespace {

class TimeLineRulerWidget: public QWidget {
public:
    using PaintHandler = std::function<void(QPainter&, const QRect&)>;
    using MouseHandler = std::function<void(QMouseEvent*)>;
    using WheelHandler = std::function<void(QWheelEvent*)>;
    using ContextHandler = std::function<void(QContextMenuEvent*)>;

    TimeLineRulerWidget(
        QWidget* aParent, PaintHandler aPaint, MouseHandler aPress, MouseHandler aMove, MouseHandler aRelease,
        MouseHandler aDoubleClick, WheelHandler aWheel, ContextHandler aContext
    ):
        QWidget(aParent),
        mPaint(std::move(aPaint)),
        mPress(std::move(aPress)),
        mMove(std::move(aMove)),
        mRelease(std::move(aRelease)),
        mDoubleClick(std::move(aDoubleClick)),
        mWheel(std::move(aWheel)),
        mContext(std::move(aContext)) {}

    void paintEvent(QPaintEvent* aEvent) override {
        QPainter painter(this);
        mPaint(painter, aEvent->rect());
    }
    void mousePressEvent(QMouseEvent* aEvent) override { mPress(aEvent); }
    void mouseMoveEvent(QMouseEvent* aEvent) override { mMove(aEvent); }
    void mouseReleaseEvent(QMouseEvent* aEvent) override { mRelease(aEvent); }
    void mouseDoubleClickEvent(QMouseEvent* aEvent) override { mDoubleClick(aEvent); }
    void wheelEvent(QWheelEvent* aEvent) override { mWheel(aEvent); }
    void contextMenuEvent(QContextMenuEvent* aEvent) override { mContext(aEvent); }

private:
    PaintHandler mPaint;
    MouseHandler mPress;
    MouseHandler mMove;
    MouseHandler mRelease;
    MouseHandler mDoubleClick;
    WheelHandler mWheel;
    ContextHandler mContext;
};

} // namespace

//-------------------------------------------------------------------------------------------------
TimeLineWidget::TimeLineWidget(
    GUIResources& aResources, ViaPoint& aViaPoint, core::Animator& aAnimator, QWidget* aParent
):
    QScrollArea(aParent),
    mGUIResources(aResources),
    mProject(),
    mAnimator(aAnimator),
    mInner(),
    mCameraInfo(),
    mAbstractCursor(),
    mVerticalScrollValue(0),
    mHorizontalScrollValue(0),
    mRulerWidget(),
    mSpacePressed(false),
    mPanningHorizontalScrollBar(false),
    mPanStartX(0),
    mPanStartSliderLeft(0),
    mPanStartScrollValue(0),
    mPanSliderTravel(0),
    mTimer(),
    mElapsed(),
    mBeginFrame(),
    mLastFrame(),
    mQuickFlipStartFrame(),
    mIsQuickFlipping(false),
    mDoesLoop(false),
    mBoundarySettings() {
    mInner = new TimeLineEditorWidget(aViaPoint, this);
    mInner->onOnionSkinSettingsChanged.connect([this](const OnionSkinSettings& aSettings) {
        onOnionSkinSettingsChanged(aSettings);
        if (mRulerWidget)
            mRulerWidget->update();
    });
    mInner->onTimeLineBoundarySettingsChanged.connect([this](const TimeLineBoundarySettings& aSettings) {
        mBoundarySettings = aSettings;
    });
    mInner->setTimeLineBoundarySettings(mBoundarySettings);

    this->setWidget(mInner);
    this->setViewportMargins(0, ctrl::TimeLineEditor::kTimeRulerHeight, 0, 0);
    mRulerWidget = new TimeLineRulerWidget(
        this, [this](QPainter& aPainter, const QRect& aRect) { mInner->paintRuler(aPainter, aRect); },
        [this](QMouseEvent* aEvent) {
            if (aEvent->button() == Qt::LeftButton && (aEvent->modifiers() & Qt::AltModifier)) {
                const QPoint contentPos(
                    aEvent->pos().x() + horizontalScrollBar()->value(),
                    aEvent->pos().y() + mVerticalScrollValue
                );
                if (mInner->beginRulerFlagDrag(contentPos)) {
                    aEvent->accept();
                    return;
                }
            }
            if (mAbstractCursor.setMousePress(aEvent, mCameraInfo))
                updateCursor(mAbstractCursor);
            aEvent->accept();
        },
        [this](QMouseEvent* aEvent) {
            if ((aEvent->buttons() & Qt::LeftButton) && (aEvent->modifiers() & Qt::AltModifier)) {
                const QPoint contentPos(
                    aEvent->pos().x() + horizontalScrollBar()->value(),
                    aEvent->pos().y() + mVerticalScrollValue
                );
                if (mInner->updateRulerFlagDrag(contentPos)) {
                    aEvent->accept();
                    return;
                }
            }
            if (mAbstractCursor.setMouseMove(aEvent, mCameraInfo))
                updateCursor(mAbstractCursor);
            aEvent->accept();
        },
        [this](QMouseEvent* aEvent) {
            if (aEvent->button() == Qt::LeftButton && mInner->endRulerFlagDrag()) {
                aEvent->accept();
                return;
            }
            if (mAbstractCursor.setMouseRelease(aEvent, mCameraInfo))
                updateCursor(mAbstractCursor);
            aEvent->accept();
        },
        [this](QMouseEvent* aEvent) {
            if (mAbstractCursor.setMouseDoubleClick(aEvent, mCameraInfo))
                updateCursor(mAbstractCursor);
            aEvent->accept();
        },
        [this](QWheelEvent* aEvent) {
            updateWheel(aEvent, aEvent->position().toPoint().x());
            aEvent->accept();
        },
        [this](QContextMenuEvent* aEvent) {
            const QPoint contentPos(
                aEvent->pos().x() + horizontalScrollBar()->value(), aEvent->pos().y() + mVerticalScrollValue
            );
            mInner->showRulerContextMenu(contentPos, aEvent->globalPos());
            aEvent->accept();
        }
    );
    mRulerWidget->setGeometry(
        viewport()->geometry().left(), 0, viewport()->width(), ctrl::TimeLineEditor::kTimeRulerHeight
    );
    mRulerWidget->raise();
    mInner->raiseTimeCursor();
    this->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    this->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    this->setMouseTracking(true);
    qApp->installEventFilter(this);
    this->connect(&mTimer, &QTimer::timeout, this, &TimeLineWidget::onPlayBackUpdated);

    mGUIResources.onThemeChanged.connect(this, &TimeLineWidget::onThemeUpdated);
    mGUIResources.onScrollBarSizeChanged.connect(this, &TimeLineWidget::onScrollBarSizeChanged);

    updateCamera();
}

void TimeLineWidget::setProject(core::Project* aProject) {
    endQuickFlip();
    mProject.reset();
    if (aProject) {
        mProject = aProject->pointee();
    }
    mInner->setProject(aProject);
    mRulerWidget->update();
}

void TimeLineWidget::setPlayBackActivity(bool aIsActive) {
    if (aIsActive) {
        if (mBoundarySettings.playbackMode == TimeLinePlaybackMode::Boundaries) {
            const int startFrame = navigationStartFrame();
            const int endFrame = navigationEndFrame();
            const int current = currentFrame().get();
            if (current < startFrame || current > endFrame)
                setFrame(core::Frame(startFrame));
        }
        mTimer.setInterval(static_cast<int>(getOneFrameTime()));
        mTimer.start();
        mElapsed.start();
        mBeginFrame = currentFrame();
        mLastFrame = mBeginFrame;
    } else {
        mTimer.stop();
        mBeginFrame.set(0);
        mLastFrame.set(0);
    }
    onPlayBackStateChanged(aIsActive);
}

void TimeLineWidget::setPlayBackLoop(bool aDoesLoop) { mDoesLoop = aDoesLoop; }

void TimeLineWidget::setFrame(core::Frame aFrame) {
    mInner->setFrame(aFrame);
    mRulerWidget->update();
    onFrameUpdated();
}

void TimeLineWidget::beginQuickFlip() {
    if (mIsQuickFlipping)
        return;
    mQuickFlipStartFrame = currentFrame();
    mIsQuickFlipping = true;
    mAnimator.suspend();
}

void TimeLineWidget::updateQuickFlip(int aPixelOffset) {
    if (!mIsQuickFlipping)
        return;
    const core::Frame frame = mInner->frameAtPixelOffset(mQuickFlipStartFrame, aPixelOffset);
    if (!(frame == currentFrame()))
        setFrame(frame);
}

void TimeLineWidget::endQuickFlip() {
    if (!mIsQuickFlipping)
        return;
    mIsQuickFlipping = false;
    if (!(currentFrame() == mQuickFlipStartFrame))
        setFrame(mQuickFlipStartFrame);
    if (mTimer.isActive()) {
        mBeginFrame = currentFrame();
        mLastFrame = currentFrame();
        mElapsed.restart();
        mTimer.setInterval(static_cast<int>(getOneFrameTime()));
    }
    mAnimator.resume();
}

void TimeLineWidget::setOnionSkinSettings(const OnionSkinSettings& aSettings) {
    mInner->setOnionSkinSettings(aSettings);
    mRulerWidget->update();
}

void TimeLineWidget::toggleExtremeMarker() {
    if (!mProject)
        return;

    auto& markers = mProject->extremeMarkers();
    const int frame = currentFrame().get();
    if (markers.contains(frame)) {
        markers.remove(frame);
    } else {
        markers.insert(frame);
    }
    mInner->update();
}

void TimeLineWidget::clearExtremeMarkers() {
    if (!mProject)
        return;

    mProject->extremeMarkers().clear();
    mInner->update();
}

void TimeLineWidget::navigateToPreviousExtreme() { navigateToExtreme(false); }

void TimeLineWidget::navigateToNextExtreme() { navigateToExtreme(true); }

void TimeLineWidget::navigateToExtreme(bool aNext) {
    if (!mProject || mProject->extremeMarkers().isEmpty())
        return;

    const int current = currentFrame().get();
    const int max = qMax(0, maxFrame());
    int wrappedFrame = aNext ? max + 1 : -1;
    int targetFrame = wrappedFrame;
    for (int frame : mProject->extremeMarkers()) {
        if (frame < 0 || frame > max)
            continue;
        if (aNext) {
            wrappedFrame = qMin(wrappedFrame, frame);
            if (frame > current)
                targetFrame = qMin(targetFrame, frame);
        } else {
            wrappedFrame = qMax(wrappedFrame, frame);
            if (frame < current)
                targetFrame = qMax(targetFrame, frame);
        }
    }

    if (wrappedFrame < 0 || wrappedFrame > max)
        return;
    if (aNext ? targetFrame > max : targetFrame < 0)
        targetFrame = wrappedFrame;
    setFrame(core::Frame(targetFrame));
}

void TimeLineWidget::jumpToStart() {
    const int frame = mBoundarySettings.navigationMode == TimeLineNavigationMode::Boundaries ? navigationStartFrame() : 0;
    setFrame(core::Frame(frame));
}

void TimeLineWidget::jumpToEnd() {
    const int frame = mBoundarySettings.navigationMode == TimeLineNavigationMode::Boundaries
        ? navigationEndFrame()
        : qMax(0, maxFrame());
    setFrame(core::Frame(frame));
}

core::Frame TimeLineWidget::currentFrame() const { return mInner->currentFrame(); }

int TimeLineWidget::maxFrame() const { return mInner->maxFrame(); }

int TimeLineWidget::navigationStartFrame() const {
    const int max = qMax(0, maxFrame());
    return mBoundarySettings.hasStart ? qBound(0, mBoundarySettings.startFrame, max) : 0;
}

int TimeLineWidget::navigationEndFrame() const {
    const int max = qMax(0, maxFrame());
    return mBoundarySettings.hasEnd ? qBound(0, mBoundarySettings.endFrame, max) : max;
}

void TimeLineWidget::stepFrame(bool aForward) {
    const bool useBoundaries = mBoundarySettings.navigationMode == TimeLineNavigationMode::Boundaries;
    const int startFrame = useBoundaries ? navigationStartFrame() : 0;
    const int endFrame = useBoundaries ? navigationEndFrame() : qMax(0, mInner->maxFrame());
    core::Frame frame = currentFrame();
    if (aForward) {
        if (frame.getDecimal() >= endFrame) {
            frame.set(startFrame);
        } else {
            frame.add(1);
        }
    } else {
        if (frame.getDecimal() <= startFrame) {
            frame.set(endFrame);
        } else {
            frame.add(-1);
        }
    }
    setFrame(frame);
}

int TimeLineWidget::zoomValue() const { return mInner->zoomValue(); }

void TimeLineWidget::setZoomValue(int aValue) {
    const int zoomDelta = zoomValue() - aValue;
    if (zoomDelta != 0)
        zoomAt(zoomDelta * 120, viewport()->width() / 2);
}

void TimeLineWidget::setCurrentFrameLabelVisible(bool aVisible) {
    mInner->setCurrentFrameLabelVisible(aVisible);
    mRulerWidget->update();
}

void TimeLineWidget::zoomAt(int aDelta, int aCursorX) {
    const int oldWidth = mInner->width();
    const int oldContentX = horizontalScrollBar()->value() + aCursorX;

    mInner->updateZoom(aDelta);

    const int newWidth = mInner->width();
    const int newContentX = oldWidth > 0
        ? static_cast<int>(static_cast<double>(oldContentX) * newWidth / oldWidth)
        : oldContentX;
    const int maxScroll = std::max(0, newWidth - viewport()->width());
    horizontalScrollBar()->setValue(qBound(0, newContentX - aCursorX, maxScroll));
    updateCamera();
    onZoomChanged(mInner->zoomValue());
}

int TimeLineWidget::getFps() const { return mProject ? mProject->attribute().fps() : 60; }

double TimeLineWidget::getOneFrameTime() const { return 1000.0 / getFps(); }

QPoint TimeLineWidget::viewportTransform() const {
    // Do *not* use the value from the scrollbar itself, it does not work as intended.
    QPoint point = {-this->horizontalScrollBar()->value(), -mVerticalScrollValue};
    return point;
}

void TimeLineWidget::setScrollBarValue(const QPoint& aViewportTransform) {
    this->horizontalScrollBar()->setValue(-aViewportTransform.x());
    this->verticalScrollBar()->setValue(-aViewportTransform.y());
    mVerticalScrollValue = -aViewportTransform.y();
    mHorizontalScrollValue = -aViewportTransform.x();
}

void TimeLineWidget::updateCamera() {
    mCameraInfo.setScreenWidth(viewport()->width());
    mCameraInfo.setScreenHeight(viewport()->height());
    mCameraInfo.setLeftTopPos(QVector2D(viewportTransform()));
    mCameraInfo.setScale(1.0f);
    mInner->updateCamera(mCameraInfo);
    if (mRulerWidget)
        mRulerWidget->update();
}

void TimeLineWidget::updateCursor(const core::AbstractCursor& aCursor) {
    onCursorUpdated();
    if (mInner->updateCursor(aCursor)) {
        onFrameUpdated();
    }
    mRulerWidget->update();
}

//-------------------------------------------------------------------------------------------------
void TimeLineWidget::onTreeViewUpdated(QTreeWidgetItem* aTopNode) { mInner->updateLines(aTopNode); }

void TimeLineWidget::onScrollUpdated(int aValue) {
    this->verticalScrollBar()->setValue(aValue);
    mVerticalScrollValue = this->verticalScrollBar()->value();
    updateCamera();
}

void TimeLineWidget::onSelectionChanged(core::ObjectNode* aRepresent) { mInner->updateLineSelection(aRepresent); }

void TimeLineWidget::onPlayBackUpdated() {
    if (!mAnimator.isSuspended()) {
        const double oneFrameTime = getOneFrameTime();
        const core::Frame curFrame = currentFrame();
        double nextFrame = static_cast<double>(curFrame.getDecimal()) + 1.0;
        const bool useBoundaries = mBoundarySettings.playbackMode == TimeLinePlaybackMode::Boundaries;
        const int startFrame = useBoundaries ? navigationStartFrame() : 0;
        const int endFrame = useBoundaries ? navigationEndFrame() : qMax(0, mInner->maxFrame());

        if (useBoundaries && (curFrame.get() < startFrame || curFrame.get() > endFrame)) {
            nextFrame = startFrame;
            mBeginFrame.set(startFrame);
            mElapsed.restart();
            mTimer.setInterval(static_cast<int>(oneFrameTime));
        } else {
            if (mLastFrame == curFrame) {
                const int elapsedTime = mElapsed.elapsed();
                const double elapsedFrame = elapsedTime / oneFrameTime;
                nextFrame = static_cast<double>(mBeginFrame.getDecimal()) + elapsedFrame;

                const double nextUpdateTime = oneFrameTime * (static_cast<int>(elapsedFrame) + 1);
                const double intervalTime = nextUpdateTime - elapsedTime;
                mTimer.setInterval(std::max(static_cast<int>(intervalTime), 1));
            } else {
                mBeginFrame = curFrame;
                mElapsed.restart();
                mTimer.setInterval(static_cast<int>(oneFrameTime));
            }

            if (nextFrame > endFrame) {
                if (mDoesLoop) {
                    nextFrame = startFrame;
                    mBeginFrame.set(startFrame);
                    mElapsed.restart();
                    mTimer.setInterval(static_cast<int>(oneFrameTime));
                } else {
                    nextFrame = endFrame;
                    mProject->animator().stop();
                }
            }
        }

#if 0
        setFrame(core::Frame::fromDecimal(nextFrame));
        mLastFrame = core::Frame::fromDecimal(nextFrame);
#else
        setFrame(core::Frame(static_cast<int>(nextFrame)));
        mLastFrame = core::Frame(static_cast<int>(nextFrame));
#endif
    }
}

void TimeLineWidget::onThemeUpdated(theme::Theme& aTheme) {
    QFile stylesheet(aTheme.path() + "/stylesheet/timelinewidget.ssa");
    if (stylesheet.open(QIODevice::ReadOnly | QIODevice::Text)) {
        this->setStyleSheet(QTextStream(&stylesheet).readAll() + mGUIResources.scrollBarStyleSheet());
        mInner->updateTheme(aTheme);
    }
    mRulerWidget->update();
}

void TimeLineWidget::onScrollBarSizeChanged() { onThemeUpdated(mGUIResources.mTheme); }

void TimeLineWidget::onProjectAttributeUpdated() { mInner->updateProjectAttribute(); }

void TimeLineWidget::triggerOnTimeFormatChanged() {
    onTimeFormatChanged();
    updateCamera();
}

//-------------------------------------------------------------------------------------------------
bool TimeLineWidget::eventFilter(QObject* aObject, QEvent* aEvent) {
    Q_UNUSED(aObject);
    if (aEvent->type() == QEvent::KeyPress || aEvent->type() == QEvent::KeyRelease) {
        const QKeyEvent* keyEvent = static_cast<QKeyEvent*>(aEvent);
        if (keyEvent->key() == Qt::Key_Space && !keyEvent->isAutoRepeat())
            mSpacePressed = aEvent->type() == QEvent::KeyPress;
    } else if (aEvent->type() == QEvent::ApplicationDeactivate || aEvent->type() == QEvent::WindowDeactivate) {
        mSpacePressed = false;
        mPanningHorizontalScrollBar = false;
    }
    return false;
}

void TimeLineWidget::mouseMoveEvent(QMouseEvent* aEvent) {
    if (mPanningHorizontalScrollBar && (aEvent->buttons() & Qt::LeftButton)) {
        QScrollBar* scrollBar = horizontalScrollBar();
        QStyleOptionSlider option;
        option.initFrom(scrollBar);
        option.orientation = Qt::Horizontal;
        option.minimum = scrollBar->minimum();
        option.maximum = scrollBar->maximum();
        option.sliderPosition = scrollBar->sliderPosition();
        option.sliderValue = scrollBar->value();
        option.singleStep = scrollBar->singleStep();
        option.pageStep = scrollBar->pageStep();
        option.subControls = QStyle::SC_All;
        option.upsideDown = (!scrollBar->invertedAppearance()) != scrollBar->invertedControls();
        const QRect groove = scrollBar->style()->subControlRect(
            QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarGroove, scrollBar
        );
        if (mPanSliderTravel > 0 && scrollBar->maximum() > scrollBar->minimum()) {
            const int requestedLeft = mPanStartSliderLeft + aEvent->pos().x() - mPanStartX;
            const int sliderLeft = qBound(groove.left(), requestedLeft, groove.left() + mPanSliderTravel);
            const int sliderOffset = sliderLeft - mPanStartSliderLeft;
            qreal valueDelta = static_cast<qreal>(sliderOffset) *
                (scrollBar->maximum() - scrollBar->minimum()) / mPanSliderTravel;
            if (option.upsideDown)
                valueDelta = -valueDelta;
            const int trackEndScroll = qMax(0, mInner->maxFramePixel() - viewport()->width());
            const int maximumScroll = qMin(scrollBar->maximum(), trackEndScroll);
            const int value = qBound(
                scrollBar->minimum(), mPanStartScrollValue + qRound(valueDelta), maximumScroll
            );
            scrollBar->setSliderPosition(value);
        }
        aEvent->accept();
        return;
    }
    QScrollArea::mouseMoveEvent(aEvent);
    if (mAbstractCursor.setMouseMove(aEvent, mCameraInfo)) {
        updateCursor(mAbstractCursor);
    }
}

void TimeLineWidget::mousePressEvent(QMouseEvent* aEvent) {
    if (mSpacePressed && aEvent->button() == Qt::LeftButton) {
        QScrollBar* scrollBar = horizontalScrollBar();
        QStyleOptionSlider option;
        option.initFrom(scrollBar);
        option.orientation = Qt::Horizontal;
        option.minimum = scrollBar->minimum();
        option.maximum = scrollBar->maximum();
        option.sliderPosition = scrollBar->sliderPosition();
        option.sliderValue = scrollBar->value();
        option.singleStep = scrollBar->singleStep();
        option.pageStep = scrollBar->pageStep();
        option.subControls = QStyle::SC_All;
        const QRect slider = scrollBar->style()->subControlRect(
            QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, scrollBar
        );
        const QRect groove = scrollBar->style()->subControlRect(
            QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarGroove, scrollBar
        );
        mPanningHorizontalScrollBar = true;
        mPanStartX = aEvent->pos().x();
        mPanStartSliderLeft = slider.left();
        mPanStartScrollValue = scrollBar->value();
        mPanSliderTravel = groove.width() - slider.width();
        aEvent->accept();
        return;
    }
    QScrollArea::mousePressEvent(aEvent);
    if (mAbstractCursor.setMousePress(aEvent, mCameraInfo)) {
        updateCursor(mAbstractCursor);
    }
}

void TimeLineWidget::mouseReleaseEvent(QMouseEvent* aEvent) {
    if (mPanningHorizontalScrollBar && aEvent->button() == Qt::LeftButton) {
        mPanningHorizontalScrollBar = false;
        aEvent->accept();
        return;
    }
    QScrollArea::mouseReleaseEvent(aEvent);
    if (mAbstractCursor.setMouseRelease(aEvent, mCameraInfo)) {
        updateCursor(mAbstractCursor);
    }
}

void TimeLineWidget::mouseDoubleClickEvent(QMouseEvent* aEvent) {
    QScrollArea::mouseDoubleClickEvent(aEvent);
    if (mAbstractCursor.setMouseDoubleClick(aEvent, mCameraInfo)) {
        updateCursor(mAbstractCursor);
    }
}

void TimeLineWidget::wheelEvent(QWheelEvent* aEvent) {
    updateWheel(aEvent, aEvent->position().toPoint().x());
}

void TimeLineWidget::updateWheel(QWheelEvent* aEvent, int aCursorX) {
    aEvent->ignore();
    QPoint viewTrans = viewportTransform();
    const QPoint cursor(aCursorX, 0);
    mInner->updateWheel(aEvent);
    onZoomChanged(mInner->zoomValue());
    const QRect rectNext = mInner->rect();
    viewTrans.setX(cursor.x() * rectNext.width() / mInner->parentWidget()->size().width() * -1);
    setScrollBarValue(viewTrans);
    updateCamera();
}

void TimeLineWidget::resizeEvent(QResizeEvent* aEvent) {
    QScrollArea::resizeEvent(aEvent);
    if (mRulerWidget) {
        mRulerWidget->setGeometry(
            viewport()->geometry().left(), 0, viewport()->width(), ctrl::TimeLineEditor::kTimeRulerHeight
        );
    }
    updateCamera();
}

void TimeLineWidget::scrollContentsBy(int aDx, int aDy) {
    QScrollArea::scrollContentsBy(aDx, aDy);
    updateCamera();
}

} // namespace gui
