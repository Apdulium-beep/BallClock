#include "mainwindow.h"
#include "fakeclockserver.h"
#include <QApplication>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSlider>
#include <QTemporaryDir>
#include "feededitor.h"

class WifiUiTest {
public:
    static int run() {
        FakeClock server;if(!server.listen(QHostAddress::LocalHost,0)) return 1;
        MainWindow window;
        window.m_connectionMode->setCurrentIndex(1);
        window.m_networkAddress->setText(QString("http://127.0.0.1:%1").arg(server.serverPort()));
        if(window.m_clock!=window.m_wifi || !window.m_ports->isHidden() || window.m_networkAddress->isHidden()) return 2;
        window.m_connect->click();
        if(!waitFor([&]() { return window.m_clock->isReady() && !window.m_clock->isBusy(); })) return 3;
        auto *networks=window.findChild<QComboBox*>("wifiNetworks");auto *scan=window.findChild<QPushButton*>("scanWifiNetworks");
        if(!networks||!networks->isEditable()||networks->currentText()!="Saved home"||!scan||!scan->isEnabled())return 17;
        scan->click();if(!waitFor([&]{return server.wifiScans==1&&!server.wifiScanRunning&&!window.m_wifiScanning&&networks->count()==3&&!window.m_clock->isBusy();},5000))return 18;
        if(server.framesDuringScan)return 23;
        if(networks->currentText()!="Saved home"||window.m_dirty.contains("ssid")||server.wifiConnects||!server.receivedPassword.isEmpty()||server.settings.value("apOnly").toInt()!=1)return 19;
        networks->setCurrentIndex(networks->findText("12345"));QMetaObject::invokeMethod(networks,"textActivated",Qt::DirectConnection,Q_ARG(QString,QString("12345")));
        if(!window.m_desired.value("ssid").isString()||window.m_desired.value("ssid").toString()!="12345")return 20;
        if(!waitFor([&]{return server.settings.value("ssid").toString()=="12345"&&!window.m_clock->isBusy()&&window.m_dirty.isEmpty();},5000))return 21;
        networks->setCurrentIndex(networks->findText("Дом + & = 2.4"));QMetaObject::invokeMethod(networks,"textActivated",Qt::DirectConnection,Q_ARG(QString,QString("Дом + & = 2.4")));
        if(!waitFor([&]{return server.settings.value("ssid").toString()=="Дом + & = 2.4"&&!window.m_clock->isBusy()&&window.m_dirty.isEmpty();},5000))return 22;
        std::puts("PASS: actual desktop SSID dropdown scans through the clock, preserves draft/current network and password, keeps numeric/Unicode SSIDs as exact strings and never auto-connects.");
        server.feeds=QJsonObject{{"version",1},{"busy",-1},{"status","ready"}};
        if(!waitFor([&]{return window.m_feeds.value("version").toInt()==1&&!window.m_clock->isBusy();}))return 24;
        bool searchPassed=false;
        QTimer::singleShot(0,[&]{auto *dialog=dynamic_cast<FeedEditor*>(QApplication::activeModalWidget());if(!dialog)return;
            auto *query=dialog->findChild<QLineEdit*>("cityQuery");auto *button=dialog->findChild<QPushButton*>("citySearch");auto *message=dialog->findChild<QLabel*>("citySearchStatus");
            query->setText(" ");button->click();if(!server.cityQuery.isEmpty()||!button->isEnabled()){dialog->reject();return;}
            query->setText(QString(33,QChar(0x044f)));button->click();if(!server.cityQuery.isEmpty()||!button->isEnabled()){dialog->reject();return;}
            window.m_lastState.invalidate();query->setText("  Красноярск  ");button->click();
            if(button->isEnabled()){dialog->reject();return;}
            searchPassed=waitFor([&]{return server.cityQuery=="Красноярск"&&button->isEnabled()&&message->text().contains("Найдено городов: 1");},6000);dialog->reject();
        });
        window.editInternet();if(!searchPassed||window.m_feedEditing||!window.m_feedCommands.isEmpty())return 25;
        std::puts("PASS: actual modal city search validates empty/UTF-8 input, sends Unicode query ahead of overdue state polls, receives results and releases button.");
        auto *brightnessSlider=window.findChild<QSlider *>("brightSlider");
        if(!brightnessSlider || brightnessSlider->minimum()!=0 || brightnessSlider->maximum()!=255) return 14;
        brightnessSlider->setValue(121);
        if(qobject_cast<QSpinBox *>(window.m_fields["bright"])->value()!=121) return 15;
        if(!waitFor([&]() { return server.settings.value("bright").toInt()==121 && server.saves>0 && window.m_dirty.isEmpty(); },5000)) return 4;
        if(!waitFor([&]() { return server.receivedRgb.size()==384; })) return 5;
        auto *password=qobject_cast<QLineEdit *>(window.m_fields["pass"]);
        const auto typePassword=[&](const QString &text) {
            password->setText(text);
            QMetaObject::invokeMethod(password,"textEdited",Qt::DirectConnection,Q_ARG(QString,text));
        };
        typePassword("a");
        QElapsedTimer pause;pause.start();
        waitFor([&]() { return pause.elapsed()>=900; });
        if(password->text()!="a" || !server.receivedPassword.isEmpty() || window.m_dirty.contains("pass")) return 8;
        qobject_cast<QSpinBox *>(window.m_fields["bright"])->setValue(122);
        if(brightnessSlider->value()!=122) return 16;
        if(!waitFor([&]() { return server.settings.value("bright").toInt()==122 && !window.m_applying && window.m_dirty.isEmpty(); },5000)) return 9;
        if(password->text()!="a" || !server.receivedPassword.isEmpty()) return 10;
        const QString fullPassword="a+b & = complete password";
        typePassword(fullPassword);
        window.m_apply->click();
        if(!waitFor([&]() { return server.receivedPassword==fullPassword && !window.m_applying && window.m_dirty.isEmpty() && password->text().isEmpty(); },5000)) return 11;
        std::puts("PASS: password draft survives typing pauses and unrelated saves; explicit save sends the complete password.");
        window.findChild<QPushButton *>("applyWifiMode")->click();
        if(!waitFor([&]() { return server.wifiConnects==1 && !window.m_clock->isBusy(); },5000)) return 12;
        window.m_connect->click();
        if(!waitFor([&]() { return !window.m_clock->isOpen(); })) return 6;
        window.m_connectionMode->setCurrentIndex(0);
        if(window.m_clock!=window.m_usb || window.m_ports->isHidden() || !window.m_networkAddress->isHidden()) return 7;
        window.adoptState(QJsonObject{{"protocol",3},{"s",server.settings},{"t",QJsonObject{{"ap",1},{"wifi",0},{"ip","192.168.4.1"}}}});
        if(window.m_networkAddress->text()!="192.168.4.1") return 13;
        std::puts("PASS: direct AP mode applies without router SSID; AP IP is learned over USB.");
        std::puts("PASS: Qt Wi-Fi connection, auto-save, PC frame streaming, clean disconnect and preserved USB mode.");
        return 0;
    }
};
int main(int argc,char **argv) {
    QApplication app(argc,argv);QTemporaryDir profile;
    qputenv("BALLCLOCK_PROFILE_FILE",(profile.path()+"/profile.ini").toUtf8());
    return WifiUiTest::run();
}
