#include <QWidget>
#include <QCheckBox>
#pragma once
class CheckBox : public QWidget
{
	Q_OBJECT
public:
	CheckBox(bool* _target);
	~CheckBox();
private:
	QCheckBox* checkBox;
	bool* target;
	void SetTargetValue(bool value);

};

