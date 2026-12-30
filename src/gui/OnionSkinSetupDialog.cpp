#include "gui/OnionSkinSetupDialog.h"

#include <QColorDialog>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QWidget>

namespace gui {

OnionSkinSetupDialog::OnionSkinSetupDialog(
    OnionSkinSettings& aSettings, const std::function<void()>& aOnChanged, QWidget* aParent
):
    QDockWidget(aParent),
    mSettings(aSettings),
    mOnChanged(aOnChanged),
    mPreviousTintButton(new QPushButton(this)),
    mNextTintButton(new QPushButton(this)),
    mOpacityBox(new QSpinBox(this)),
    mBlendModeBox(new QComboBox(this)),
    mModeBox(new QComboBox(this)),
    mScopeBox(new QComboBox(this)),
    mOrderBox(new QComboBox(this)) {
    setWindowTitle(tr("Onionskin Setup"));
    setFeatures(QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable |
                QDockWidget::DockWidgetClosable);
    setAllowedAreas(Qt::AllDockWidgetAreas);

    auto content = new QWidget(this);
    auto layout = new QGridLayout(content);
    mPreviousTintButton->setFixedSize(48, 24);
    mNextTintButton->setFixedSize(48, 24);
    updateTintButton(mPreviousTintButton, mSettings.previousTint);
    updateTintButton(mNextTintButton, mSettings.nextTint);

    connect(mPreviousTintButton, &QPushButton::clicked, this, [this]() { chooseTint(true); });
    connect(mNextTintButton, &QPushButton::clicked, this, [this]() { chooseTint(false); });

    mOpacityBox->setRange(0, 100);
    mOpacityBox->setSuffix("%");
    mOpacityBox->setValue(qRound(mSettings.initialOpacity * 100.0f));
    connect(mOpacityBox, static_cast<void (QSpinBox::*)(int)>(&QSpinBox::valueChanged), this, [this](int aValue) {
        mSettings.initialOpacity = aValue / 100.0f;
        mOnChanged();
    });
    layout->addWidget(new QLabel(tr("Prev"), content), 0, 0);
    layout->addWidget(mPreviousTintButton, 0, 1);
    layout->addWidget(new QLabel(tr("Opacity"), content), 0, 2);
    layout->addWidget(mOpacityBox, 0, 3);

    mBlendModeBox->addItem(tr("Normal"), static_cast<int>(OnionSkinBlendMode::Normal));
    mBlendModeBox->addItem(tr("Multiply"), static_cast<int>(OnionSkinBlendMode::Multiply));
    mBlendModeBox->addItem(tr("Difference"), static_cast<int>(OnionSkinBlendMode::Difference));
    mBlendModeBox->setCurrentIndex(mBlendModeBox->findData(static_cast<int>(mSettings.blendMode)));
    connect(
        mBlendModeBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
        [this](int aIndex) {
            mSettings.blendMode = static_cast<OnionSkinBlendMode>(mBlendModeBox->itemData(aIndex).toInt());
            mOnChanged();
        }
    );
    layout->addWidget(new QLabel(tr("Next"), content), 1, 0);
    layout->addWidget(mNextTintButton, 1, 1);
    layout->addWidget(new QLabel(tr("Effect"), content), 1, 2);
    layout->addWidget(mBlendModeBox, 1, 3);

    auto separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator, 2, 0, 1, 4);

    mModeBox->addItem(tr("Normal"), static_cast<int>(OnionSkinMode::Normal));
    mModeBox->addItem(tr("Fixed"), static_cast<int>(OnionSkinMode::Fixed));
    mModeBox->addItem(tr("Extremes"), static_cast<int>(OnionSkinMode::Extremes));
    mModeBox->setCurrentIndex(mModeBox->findData(static_cast<int>(mSettings.mode)));
    connect(mModeBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this, [this](int aIndex) {
        mSettings.mode = static_cast<OnionSkinMode>(mModeBox->itemData(aIndex).toInt());
        mOnChanged();
    });
    layout->addWidget(new QLabel(tr("Mode"), content), 3, 0);
    layout->addWidget(mModeBox, 3, 1, 1, 3);

    mScopeBox->addItem(tr("Scene"), static_cast<int>(OnionSkinScope::Scene));
    mScopeBox->addItem(tr("Current"), static_cast<int>(OnionSkinScope::CurrentLayerAndDescendants));
    mScopeBox->setCurrentIndex(mScopeBox->findData(static_cast<int>(mSettings.scope)));
    connect(
        mScopeBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
        [this](int aIndex) {
            mSettings.scope = static_cast<OnionSkinScope>(mScopeBox->itemData(aIndex).toInt());
            mOnChanged();
        }
    );
    layout->addWidget(new QLabel(tr("Layers"), content), 4, 0);
    layout->addWidget(mScopeBox, 4, 1, 1, 3);

    mOrderBox->addItem(tr("Front"), static_cast<int>(OnionSkinOrder::InFront));
    mOrderBox->addItem(tr("Behind"), static_cast<int>(OnionSkinOrder::BehindCurrentFrame));
    mOrderBox->setCurrentIndex(mOrderBox->findData(static_cast<int>(mSettings.order)));
    connect(
        mOrderBox, static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged), this,
        [this](int aIndex) {
            mSettings.order = static_cast<OnionSkinOrder>(mOrderBox->itemData(aIndex).toInt());
            mOnChanged();
        }
    );
    layout->addWidget(new QLabel(tr("Order"), content), 5, 0);
    layout->addWidget(mOrderBox, 5, 1, 1, 3);
    layout->setRowStretch(6, 1);

    setWidget(content);
    resize(sizeHint());
}

void OnionSkinSetupDialog::setMode(OnionSkinMode aMode) {
    const QSignalBlocker blocker(mModeBox);
    mModeBox->setCurrentIndex(mModeBox->findData(static_cast<int>(aMode)));
}

void OnionSkinSetupDialog::chooseTint(bool aPrevious) {
    QColor& tint = aPrevious ? mSettings.previousTint : mSettings.nextTint;
    const QColor color = QColorDialog::getColor(tint, this, aPrevious ? tr("Previous tint") : tr("Next tint"));
    if (!color.isValid())
        return;

    tint = color;
    updateTintButton(aPrevious ? mPreviousTintButton : mNextTintButton, tint);
    mOnChanged();
}

void OnionSkinSetupDialog::updateTintButton(QPushButton* aButton, const QColor& aColor) {
    aButton->setStyleSheet(QString("QPushButton { background-color: %1; }").arg(aColor.name()));
}

} // namespace gui
