#ifndef GUI_PLAYBACKWIDGET_H
#define GUI_PLAYBACKWIDGET_H

#include <vector>
#include <functional>
#include <QColor>
#include <QWidget>
#include <QPushButton>
#include <QSpinBox>
#include "gui/GUIResources.h"
#include "util/Signaler.h"

namespace gui {

class PlayBackWidget: public QWidget {
    Q_OBJECT
public:
    enum PushType {
        PushType_Play,
        PushType_Pause,
        PushType_Step,
        PushType_StepBack,
        PushType_Rewind,
        PushType_Loop,
        PushType_NoLoop,
        PushType_Fast
    };
    typedef std::function<void(PushType)> PushDelegate;

    PlayBackWidget(GUIResources& aResources, QWidget* aParent);

    void setPushDelegate(const PushDelegate& aDelegate);
    bool isLoopChecked();
    void checkLoop(bool checkStatus);
    void PlayPause();
    int constantWidth() const;
    void pushPauseButton();
    void setZoomValue(int aValue);

    util::Signaler<void(int)> onZoomValueChanged;
    util::Signaler<void()> onExtremeToggleRequested;
    util::Signaler<void()> onClearExtremesRequested;

private:
    QPushButton*
    createButton(const QString& aName, bool aIsCheckable, int aRow, int aColumn, const QString& aToolTip);
    GUIResources& mGUIResources;
    std::vector<QPushButton*> mButtons;
    QSpinBox* mZoomSpinBox;
    QPushButton* mExtremeButton;
    QPushButton* mClearExtremesButton;
    PushDelegate mPushDelegate;
    QPushButton* createColorButton(const QString& aName, const QString& aToolTip, const QColor& aColor, int aColumn);
    void onThemeUpdated(theme::Theme&);
};

} // namespace gui

#endif // GUI_PLAYBACKWIDGET_H
