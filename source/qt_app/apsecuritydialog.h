#pragma once
#include <QDialog>
#include <QCheckBox>
#include <QLineEdit>
#include <QLabel>
#include <QVBoxLayout>
#include <QDialogButtonBox>

class ApSecurityDialog:public QDialog {
public:
    QString password;bool change=false;
    explicit ApSecurityDialog(bool secured,QWidget *parent=nullptr):QDialog(parent){
        setWindowTitle("Пароль точки BallClock · 2.0");resize(460,300);
        auto *layout=new QVBoxLayout(this);
        auto *enabled=new QCheckBox("Защитить точку BallClock паролем WPA2");enabled->setObjectName("apProtected");enabled->setChecked(secured);layout->addWidget(enabled);
        auto *input=new QLineEdit;input->setObjectName("apPassword");input->setEchoMode(QLineEdit::Password);input->setMaxLength(63);input->setPlaceholderText(secured?"Новый пароль (пусто — оставить прежний)":"Пароль: 8–63 латинских символа");layout->addWidget(input);
        auto *confirm=new QLineEdit;confirm->setObjectName("apPasswordConfirm");confirm->setEchoMode(QLineEdit::Password);confirm->setMaxLength(63);confirm->setPlaceholderText("Повторите новый пароль");layout->addWidget(confirm);
        auto *note=new QLabel("Это пароль сети BallClock, не пароль домашнего роутера. После применения устройства отключатся от точки; подключитесь к BallClock заново с новым паролем. При необходимости доступ можно восстановить через USB. Сохранённый пароль не показывается.");note->setWordWrap(true);layout->addWidget(note);
        auto *error=new QLabel;error->setObjectName("apPasswordError");error->setWordWrap(true);layout->addWidget(error);
        auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);
        auto update=[=]{input->setEnabled(enabled->isChecked());confirm->setEnabled(enabled->isChecked());};update();connect(enabled,&QCheckBox::toggled,this,update);
        connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);
        connect(buttons,&QDialogButtonBox::accepted,this,[=]{
            password=enabled->isChecked()?input->text():QString();
            if(enabled->isChecked()&&password.isEmpty()&&secured){change=false;accept();return;}
            bool valid=password.isEmpty()&&!enabled->isChecked();
            if(enabled->isChecked()){valid=password.size()>=8&&password.size()<=63;for(auto c:password)if(c.unicode()<32||c.unicode()>126)valid=false;}
            if(!valid){error->setText("Пароль: 8–63 печатных ASCII-символа (латиница, цифры, знаки).");return;}
            if(enabled->isChecked()&&password!=confirm->text()){error->setText("Пароли не совпадают.");return;}
            change=secured||enabled->isChecked();accept();
        });
    }
};
