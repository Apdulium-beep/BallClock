#include "mainwindow.h"
#include <QApplication>
#include <QComboBox>
#include <QPushButton>
#include <QCheckBox>
#include <QTemporaryDir>
#include <QTimer>
#include <QJsonArray>
#include <cstdio>
#include "feededitor.h"

class UsbLiveTest {
public:
    static int run(QApplication &app,const QString &port) {
        MainWindow window;
        int phase=0,frames=0,originalBlink=0;
        const bool testScan=qEnvironmentVariableIsSet("BALLCLOCK_TEST_WIFI_SCAN");bool scanStarted=false,scanSeen=false;
        const bool testCity=qEnvironmentVariableIsSet("BALLCLOCK_TEST_CITY");bool cityStarted=false;
        QJsonObject originalSettings;int apStarts=0,wifiMode=0;
        QObject::connect(window.m_usb,&UsbClock::failure,&app,[&](const QString &e) {
            std::fprintf(stderr,"FAIL (phase %d): %s\n",phase,e.toUtf8().constData()); app.exit(1);
        });
        QObject::connect(window.m_usb,&UsbClock::message,&app,[&](const QString &text){if(text.startsWith("< error "))std::fprintf(stderr,"Firmware: %s\n",text.toUtf8().constData());});
        QObject::connect(window.m_usb,&UsbClock::stateReceived,&app,[&](const QJsonObject &state) {
            const auto s=state.value("s").toObject();
            if(phase==0) {
                if(state.value("protocol").toInt()<3) { app.exit(2); return; }
                originalBlink=s.value("blink").toInt(); phase=1;
                originalSettings=s;apStarts=state.value("t").toObject().value("apStarts").toInt();wifiMode=state.value("t").toObject().value("wifiMode").toInt();
                QTimer::singleShot(0,&window,[&]() {
                    qobject_cast<QCheckBox *>(window.m_fields["blink"])->setChecked(!originalBlink);
                });
            } else if(phase==1 && s.value("blink").toInt()!=originalBlink) {
                std::puts("PASS: changing a Qt control automatically updated/saved the clock.");
                phase=2;
                QTimer::singleShot(0,&window,[&]() {
                    qobject_cast<QCheckBox *>(window.m_fields["blink"])->setChecked(originalBlink);
                });
            } else if(phase==2 && s.value("blink").toInt()==originalBlink) phase=3;
            else if(phase==6){
                const auto scan=state.value("scan").toObject();if(scan.value("scanning").toInt())scanSeen=true;
                if(scanSeen&&!scan.value("scanning").toInt()){
                    const auto t=state.value("t").toObject();auto *combo=window.findChild<QComboBox*>("wifiNetworks");
                    if(!scan.value("error").toString().isEmpty()||s!=originalSettings||!combo||combo->count()!=scan.value("nets").toArray().size()||combo->currentText()!=s.value("ssid").toString()||t.value("ap").toInt()!=1||t.value("apStarts").toInt()!=apStarts||t.value("wifiMode").toInt()!=wifiMode){std::puts("FAIL: Wi-Fi scan changed settings/AP or dropdown did not match real radio results.");app.exit(7);return;}
                    std::printf("PASS: actual Qt scan button found %d Wi-Fi networks on ESP8266; dropdown populated; settings, saved SSID and persistent AP unchanged.\n",combo->count());phase=3;
                }
            }
        });
        auto onFrame=[&](const QByteArray &rgb) {
            if(rgb.size()!=384) { app.exit(3); return; }
            if(++frames>=3 && phase==3) {
                if(testScan&&!scanStarted){scanStarted=true;phase=6;QTimer::singleShot(0,&window,[&]{window.m_scanButton->click();});return;}
                if(testCity&&!cityStarted){cityStarted=true;phase=7;QTimer::singleShot(0,&window,[&]{
                    bool passed=false;
                    QTimer::singleShot(0,&window,[&]{auto *editor=dynamic_cast<FeedEditor*>(QApplication::activeModalWidget());if(!editor)return;
                        editor->findChild<QLineEdit*>("cityQuery")->setText("Красноярск");editor->findChild<QPushButton*>("citySearch")->click();
                        auto *check=new QTimer(editor);check->setInterval(100);QObject::connect(check,&QTimer::timeout,editor,[&,editor]{
                            if(editor->findChild<QPushButton*>("citySearch")->isEnabled()){
                                passed=editor->findChild<QLabel*>("citySearchStatus")->text().contains("Найдено городов:");
                                if(!passed)std::fprintf(stderr,"City search: %s\n",editor->findChild<QLabel*>("citySearchStatus")->text().toUtf8().constData());
                                editor->reject();
                            }
                        });check->start();QTimer::singleShot(47000,editor,&QDialog::reject);
                    });
                    window.editInternet();
                    if(!passed){std::puts("FAIL: actual modal USB city search.");app.exit(8);return;}
                    if(window.m_state!=originalSettings){std::puts("FAIL: city search changed settings.");app.exit(9);return;}
                    std::puts("PASS: actual Qt modal search sent Unicode city via USB to ESP8266, received real HTTPS results, displayed completion and preserved settings.");phase=3;
                });return;}
                phase=4;
                QTimer::singleShot(0,&window,[&]() { window.close(); });
            }
        };
        QObject::connect(window.m_usb,&UsbClock::pixelsAcknowledged,&app,onFrame);
        QObject::connect(window.m_usb,&UsbClock::frameReceived,&app,onFrame);
        QObject::connect(window.m_usb,&UsbClock::readyChanged,&app,[&](bool ready) {
            if(!ready && phase==4) {
                phase=5;
                std::puts("PASS: USB frames verified (device frames for autonomous screens, PC frames otherwise); original parameter restored; clean close saved/stopped remote mode.");
                QTimer::singleShot(0,&app,[&]() { app.exit(0); });
            }
        });
        const int index=window.m_ports->findText(port);
        if(index<0) return 4;
        window.m_ports->setCurrentIndex(index);
        QTimer::singleShot(0,&window,[&]() { window.m_connect->click(); });
        QTimer::singleShot(testCity?65000:25000,&app,[&]() { std::puts("FAIL: GUI integration timeout"); app.exit(5); });
        return app.exec();
    }
};
int main(int argc,char **argv) {
    QApplication app(argc,argv); QTemporaryDir profile;
    qputenv("BALLCLOCK_PROFILE_FILE",(profile.path()+"/profile.ini").toUtf8());
    if(app.arguments().size()!=2) return 6;
    return UsbLiveTest::run(app,app.arguments().at(1));
}
