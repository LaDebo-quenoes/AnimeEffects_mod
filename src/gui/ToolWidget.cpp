#include "gui/ToolWidget.h"
#include "gui/KeyCommandMap.h"
#include <QSignalBlocker>

namespace gui {
namespace {
const int kButtonColumnWidth = 36;
const int kSectionSpacing = 8;
const int kPropertiesLeftPadding = 12;
}

ToolWidget::ToolWidget(
    ViaPoint& aViaPoint,
    GUIResources& aResources,
    KeyCommandMap& aKeyCommandMap,
    const QSize& aSizeHint,
    QWidget* aParent
):
    QWidget(aParent),
    mViaPoint(aViaPoint),
    mResources(aResources),
    mKeyCommandMap(aKeyCommandMap),
    mSizeHint(aSizeHint),
    mViewPanel(),
    mModePanel(),
    mComposition(Composition::Vertical),
    mDriver(),
    mFFDTransformSlot(),
    mToolType(ctrl::ToolType_TERM),
    mSRTPanel(),
    mFFDPanel(),
    mBonePanel(),
    mPosePanel(),
    mMeshPanel() {
    createViewPanel();

    createModePanel();
    mViewPanel->setTitle(QString());
    mViewPanel->setFlat(true);
    mModePanel->setTitle(QString());
    mModePanel->setFlat(true);
    setPanelActivity(false);

    mSRTPanel = new tool::SRTPanel(this, mResources);
    mSRTPanel->onParamUpdated.connect(this, &ToolWidget::onParamUpdated);
    mSRTPanel->hide();

    mFFDPanel = new tool::FFDPanel(this, mResources);
    mFFDPanel->onParamUpdated.connect(this, &ToolWidget::onParamUpdated);
    mFFDPanel->hide();

    mBonePanel = new tool::BonePanel(this, mResources);
    mBonePanel->onParamUpdated.connect(this, &ToolWidget::onParamUpdated);
    mBonePanel->onCopyBonesRequested.connect(this, &ToolWidget::onCopyBonesRequested);
    mBonePanel->onPasteBonesRequested.connect(this, &ToolWidget::onPasteBonesRequested);
    mBonePanel->hide();

    mPosePanel = new tool::PosePanel(this, mResources);
    mPosePanel->onParamUpdated.connect(this, &ToolWidget::onParamUpdated);
    mPosePanel->onCopyPoseRequested.connect(this, &ToolWidget::onCopyPoseRequested);
    mPosePanel->onPastePoseRequested.connect(this, &ToolWidget::onPastePoseRequested);
    mPosePanel->hide();

    mMeshPanel = new tool::MeshPanel(this, mResources);
    mMeshPanel->onParamUpdated.connect(this, &ToolWidget::onParamUpdated);
    mMeshPanel->onCopyMeshDataRequested.connect(this, &ToolWidget::onCopyMeshDataRequested);
    mMeshPanel->onPasteMeshDataRequested.connect(this, &ToolWidget::onPasteMeshDataRequested);
    mMeshPanel->onCopyMeshAndFFDDataRequested.connect(this, &ToolWidget::onCopyMeshAndFFDDataRequested);
    mMeshPanel->onPasteMeshAndFFDDataRequested.connect(this, &ToolWidget::onPasteMeshAndFFDDataRequested);
    mMeshPanel->hide();

    updateGeometry();

    // key binding
    if (mViaPoint.keyCommandMap()) {
        {
            auto key = mViaPoint.keyCommandMap()->get("SelectCursor");
            if (key)
                key->invoker = [=]() { this->mModePanel->pushButton(ctrl::ToolType_Cursor); };
        }
        {
            auto key = mViaPoint.keyCommandMap()->get("SelectSRT");
            if (key)
                key->invoker = [=]() { this->mModePanel->pushButton(ctrl::ToolType_SRT); };
        }
        {
            auto key = mViaPoint.keyCommandMap()->get("SelectBone");
            if (key)
                key->invoker = [=]() { this->mModePanel->pushButton(ctrl::ToolType_Bone); };
        }
        {
            auto key = mViaPoint.keyCommandMap()->get("SelectPose");
            if (key)
                key->invoker = [=]() { this->mModePanel->pushButton(ctrl::ToolType_Pose); };
        }
        {
            auto key = mViaPoint.keyCommandMap()->get("SelectMesh");
            if (key)
                key->invoker = [=]() { this->mModePanel->pushButton(ctrl::ToolType_Mesh); };
        }
        {
            auto key = mViaPoint.keyCommandMap()->get("SelectFFD");
            if (key)
                key->invoker = [=]() { this->mModePanel->pushButton(ctrl::ToolType_FFD); };
        }
    }
}

void ToolWidget::setDriver(ctrl::Driver* aDriver) {
    mDriver = aDriver;

    if (mDriver) {
        mFFDTransformSlot = mDriver->onFFDTransformStateChanged.connect(
            [this](bool aIsActive) { mFFDPanel->setFreeTransformActive(aIsActive); }
        );
        mDriver->setTool(mToolType);
        setPanelActivity(true);
    } else {
        setPanelActivity(false);
    }
}

void ToolWidget::setComposition(Composition aComposition) {
    if (mComposition == aComposition)
        return;

    mComposition = aComposition;
    const bool isVertical = mComposition == Composition::Vertical;
    mViewPanel->setTitle(isVertical ? QString() : tr("View Settings"));
    mViewPanel->setFlat(isVertical);
    mModePanel->setTitle(isVertical ? QString() : tr("Toolbox"));
    mModePanel->setFlat(isVertical);
    updateGeometry();
}

void ToolWidget::setOnionSkinEnabled(bool aEnabled) {
    const QSignalBlocker blocker(mViewPanel->button(2));
    mViewPanel->button(2)->setChecked(aEnabled);
}

void ToolWidget::prepareForContextChange(const QString& aReason) {
    if (mDriver) {
        mDriver->prepareForContextChange(aReason);
        if (mFFDTransformSlot.isValid()) {
            mDriver->onFFDTransformStateChanged.disconnect(mFFDTransformSlot);
            mFFDTransformSlot = util::SlotId();
        }
    }
}

void ToolWidget::adjustFFDBrushRadiusBySteps(int aSteps) { mFFDPanel->adjustBrushRadiusBySteps(aSteps); }

void ToolWidget::createViewPanel() {
    if (mViewPanel)
        delete mViewPanel;
    mViewPanel = new tool::ViewPanel(this, mResources);

    mViewPanel->addButton("showmesh", true, tr("Show mesh"), [=](bool aChecked) {
        this->viewSetting().showLayerMesh = aChecked;
        this->onViewSettingChanged(this->viewSetting());
    });
    mViewPanel->addButton("cutimages", true, tr("Do not draw outside the frame"), [=](bool aChecked) {
        this->viewSetting().cutImagesByTheFrame = aChecked;
        this->onViewSettingChanged(this->viewSetting());
    });
    mViewPanel->addButton("animation", true, tr("Toggle onionskin"), [=](bool aChecked) {
        this->onOnionSkinToggled(aChecked);
    });
}

void ToolWidget::createModePanel() {
    if (mModePanel)
        delete mModePanel;
    mModePanel = new tool::ModePanel(this, mResources, [=](ctrl::ToolType aType, bool aChecked) {
        this->onModePanelPushed(aType, aChecked);
    });
}

void ToolWidget::setPanelActivity(bool aIsActive) {
    if (mModePanel) {
        for (int i = 0; i < ctrl::ToolType_TERM; ++i) {
            setButtonActivity((ctrl::ToolType)i, aIsActive);
        }
    }
}

void ToolWidget::setButtonActivity(ctrl::ToolType aType, bool aIsActive) {
    if (mModePanel) {
        if (aIsActive) {
            mModePanel->button(aType)->setEnabled(true);
        } else {
            if (mModePanel->button(aType)->isChecked()) {
                mModePanel->button(aType)->setChecked(false);
            }
            mModePanel->button(aType)->setEnabled(false);
        }
    }
}

void ToolWidget::onModePanelPushed(ctrl::ToolType aType, bool aChecked) {
    if (mDriver && mToolType != ctrl::ToolType_TERM) {
        onFinalizeTool(mToolType);
    }

    mToolType = aChecked ? aType : ctrl::ToolType_TERM;

    if (mDriver) {
        mDriver->setTool(mToolType);

        onToolChanged(mToolType);

        mSRTPanel->hide();
        mFFDPanel->hide();
        mBonePanel->hide();
        mPosePanel->hide();
        mMeshPanel->hide();

        QSettings settings;
        auto autoshowmesh = settings.value("generalsettings/tools/autoshowmesh");
        if (autoshowmesh.isValid() && autoshowmesh.toBool()) {
            if (mToolType != ctrl::ToolType_FFD) {
                if (meshFromFunction) {
                    meshFromFunction = false;
                    showHideMesh(false);
                }
            }
        }

        if (mToolType == ctrl::ToolType_SRT) {
            mSRTPanel->show();
        } else if (mToolType == ctrl::ToolType_Bone) {
            mBonePanel->show();
        } else if (mToolType == ctrl::ToolType_Pose) {
            mPosePanel->show();
        } else if (mToolType == ctrl::ToolType_FFD) {
            if (autoshowmesh.isValid() && autoshowmesh.toBool()) {
                showHideMesh(true);
            }
            mFFDPanel->show();
        } else if (mToolType == ctrl::ToolType_Mesh) {
            mMeshPanel->show();
        }
        onParamUpdated(false);

        onVisualUpdated();
    }
}

void ToolWidget::onParamUpdated(bool aLayoutChanged) {
    if (mDriver) {
        if (aLayoutChanged) {
            updateGeometry();
        }

        if (mToolType == ctrl::ToolType_SRT) {
            mDriver->updateParam(mSRTPanel->param());
            onVisualUpdated();
        } else if (mToolType == ctrl::ToolType_Bone) {
            mDriver->updateParam(mBonePanel->param());
            onVisualUpdated();
        } else if (mToolType == ctrl::ToolType_Pose) {
            mDriver->updateParam(mPosePanel->param());
            onVisualUpdated();
        } else if (mToolType == ctrl::ToolType_FFD) {
            mDriver->updateParam(mFFDPanel->param());
            onVisualUpdated();
        } else if (mToolType == ctrl::ToolType_Mesh) {
            mDriver->updateParam(mMeshPanel->param());
            onVisualUpdated();
        }
    }
}

void ToolWidget::onCopyMeshDataRequested() {
    if (mDriver) {
        mDriver->copyImageMeshData();
    }
}

void ToolWidget::onPasteMeshDataRequested() {
    if (mDriver) {
        mDriver->pasteMeshData();
    }
}

void ToolWidget::onCopyMeshAndFFDDataRequested() {
    if (mDriver) {
        mDriver->copyMeshAndFFDData();
    }
}

void ToolWidget::onPasteMeshAndFFDDataRequested() {
    if (mDriver) {
        mDriver->pasteMeshAndFFDData();
    }
}

void ToolWidget::onCopyBonesRequested() {
    if (mDriver) {
        mDriver->copyBones();
    }
}

void ToolWidget::onPasteBonesRequested() {
    if (mDriver) {
        mDriver->pasteBones();
    }
}

void ToolWidget::onCopyPoseRequested() {
    if (mDriver) {
        mDriver->copyPose();
    }
}

void ToolWidget::onPastePoseRequested() {
    if (mDriver) {
        mDriver->pastePose();
    }
}

void ToolWidget::resizeEvent(QResizeEvent* aEvent) {
    QWidget::resizeEvent(aEvent);
    updateGeometry();
}

void ToolWidget::updateGeometry() {
    const int width = this->width();
    int propertiesX = 0;
    int propertiesY = 0;
    int propertiesWidth = 0;

    if (mComposition == Composition::Vertical) {
        const int viewBottom = mViewPanel->updateGeometry(QPoint(0, 0), kButtonColumnWidth);
        mModePanel->updateGeometry(QPoint(0, viewBottom + kSectionSpacing), kButtonColumnWidth);
        propertiesX = kButtonColumnWidth + kPropertiesLeftPadding;
        propertiesWidth = qMax(0, width - propertiesX - 3);
    } else {
        propertiesY = mViewPanel->updateGeometry(QPoint(3, 0), qMax(0, width - 6));
        propertiesY = mModePanel->updateGeometry(QPoint(3, propertiesY), qMax(0, width - 6));
        propertiesY += kSectionSpacing;
        propertiesWidth = qMax(0, width - 6);
        propertiesX = 3;
    }

    const QPoint propertiesPos(propertiesX, propertiesY);
    mSRTPanel->updateGeometry(propertiesPos, propertiesWidth);
    mBonePanel->updateGeometry(propertiesPos, propertiesWidth);
    mPosePanel->updateGeometry(propertiesPos, propertiesWidth);
    mFFDPanel->updateGeometry(propertiesPos, propertiesWidth);
    mMeshPanel->updateGeometry(propertiesPos, propertiesWidth);
}

} // namespace gui
