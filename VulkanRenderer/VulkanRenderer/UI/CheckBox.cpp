#include "CheckBox.h"
#include <QHBoxLayout>
CheckBox::CheckBox(bool* _target) {
	
	target = _target;
	checkBox = new QCheckBox();
	checkBox->setChecked(*target);
	connect(checkBox, &QCheckBox::toggled, this, &CheckBox::SetTargetValue);
	QHBoxLayout* layout = new QHBoxLayout(this);
	layout->addWidget(checkBox);
}

CheckBox::~CheckBox() {

}

void CheckBox::SetTargetValue(bool value) {
	*target = value;
}