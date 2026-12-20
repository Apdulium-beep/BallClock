#include "mainwindow.h"
#include <QApplication>
#include <QCheckBox>
#include <QSpinBox>
#include <QJsonDocument>
#include <cstdio>
#include <QTemporaryDir>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QTimer>
#include <QToolButton>
#include "infotext.h"
#include <QPushButton>
#include "arteditor.h"
#include <QSettings>
#include "timezones.h"
#include "feededitor.h"
#include "apsecuritydialog.h"
#include <QTabWidget>
#include <QScrollArea>
#include <QScrollBar>
#include <QDir>
#include <QKeyEvent>
#include <QBoxLayout>
#include <QFontDatabase>

class SettingsUiTest {
public:
    static int run() {
        MainWindow window;
        const auto state = QJsonDocument::fromJson(R"({"protocol":2,"s":{"autoB":1,"bright":90,"font":2,"color":"12abef","pal":8,"night":1,"speed":72},"t":{"time":"08:15:33","adc":42,"night":1,"ip":"192.168.4.1"}})").object();
        window.adoptState(state);
        if (!window.m_dirty.isEmpty()) return 1; // reading must never send/dirty any field
        if (!qobject_cast<QCheckBox *>(window.m_fields["autoB"])->isChecked()) return 2;
        auto *bright = qobject_cast<QSpinBox *>(window.m_fields["bright"]);
        if (bright->value() != 90) return 3;
        bright->setValue(91);
        if (window.m_dirty.size()!=1 || window.m_dirty.value("bright")!="91") return 4;
        window.adoptState(state);
        if (bright->value()!=91 || window.m_dirty.contains("autoB")) return 5; // retain unsent edits
        bright->setValue(90);
        if (!window.m_dirty.isEmpty()) return 6;
        auto shared=state;auto settings=shared.value("s").toObject();
        settings.insert("grad0","Северное сияние|123456,38c3ff,91e0c2,ffffff");shared.insert("s",settings);
        window.adoptState(shared);
        auto *pal=qobject_cast<QComboBox *>(window.m_fields["pal"]);
        if(pal->itemText(9)!="Северное сияние"||!window.m_dirty.isEmpty())return 7;
        window.changed("pal","9");
        QTimer::singleShot(0,[&]{auto *dialog=qobject_cast<QDialog *>(QApplication::activeModalWidget());if(!dialog)return;dialog->findChild<QLineEdit *>("gradientName")->setText("Мой закат");dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();});
        window.editGradient(true);
        if(!window.m_dirty.value("grad0").startsWith("Мой закат|"))return 8;
        window.adoptState(shared);
        if(!window.m_desired.value("grad0").toString().startsWith("Мой закат|"))return 9;
        window.m_dirty.clear();window.adoptState(shared);
        if(pal->itemText(9)!="Северное сияние")return 10;
        ArtEditor drawing("Картина",QByteArray(3712,'0'));
        drawing.canvas->clicked(1);
        for(auto *button:drawing.findChildren<QPushButton *>())if(button->text()=="Применить к выделенным")button->click();
        if(drawing.canvas->pixels[1].effect!=1||drawing.canvas->pixels[0].effect!=0||!artDataValid(drawing.encoded().constData()))return 11;
        drawing.tool->setCurrentIndex(1);drawing.effect->setCurrentIndex(3);drawing.phase->setValue(64);drawing.canvas->clicked(127);
        if(drawing.canvas->pixels[127].effect!=3||drawing.canvas->pixels[127].phase!=64)return 12;
        bool edited=false;
        QTimer::singleShot(0,[&]{
            auto *dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if(!dialog)return;
            dialog->grab().save(QCoreApplication::applicationDirPath()+"/digits.png");
            for(auto *dot:dialog->findChildren<QToolButton*>())
                if(dot->accessibleName()=="Ряд 1, шарик 1"){dot->click();edited=true;break;}
            for(auto *b:dialog->findChildren<QPushButton*>())
                if(b->text()=="Применить свой шрифт"){b->click();return;}
            dialog->reject();
        });
        window.editDigits();
        if(!edited||window.m_dirty.value("digitFont").size()!=50||window.m_desired.value("font").toInt()!=3)return 101;
        window.m_dirty.clear();
        bool changedDot = false;
        QTimer::singleShot(0, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (auto *dot : dialog->findChildren<QToolButton *>()) {
                if (dot->accessibleName() != "Ряд 1, точка 1") continue;
                dot->click();
                changedDot = dot->isChecked();
                break;
            }
            dialog->accept();
        });
        window.editFont();
        QSettings fontProfile(qEnvironmentVariable("BALLCLOCK_PROFILE_FILE"), QSettings::IniFormat);
        const QByteArray fontData = fontProfile.value("infoFont").toByteArray();
        if (!changedDot || !infoCustomValid(fontData.constData(), fontData.size()) ||
            infoDecodeRow(fontData.constData()) != (infofont::rowMask('A', 0) | 1)) return 41;
        bool restoredDot = false;
        QTimer::singleShot(0, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (auto *dot : dialog->findChildren<QToolButton *>())
                if (dot->accessibleName() == "Ряд 1, точка 1") restoredDot = dot->isChecked();
            dialog->accept();
        });
        window.editFont();
        if (!restoredDot) return 42;
        std::puts("PASS: edited font rows persist and reopen in the native font editor.");
        std::puts("PASS: native drawing editor selected-pixel apply, brush, per-pixel phase and encoded export.");
        std::puts("PASS: clock-owned gradient names load in Qt without writes; visual dialog rename stages preset; incoming reads retain unsent edits.");
        std::puts("PASS: actual settings loaded without writes; auto-brightness retained; only edited fields dirty.");
        if(timezoneValid(416)||!timezoneValid(420)||!timezoneValid(345)||timezoneRounded(416)!=420||timezoneRounded(-416)!=-420)return 13;
        auto tzState=shared;auto tzSettings=tzState.value("s").toObject();tzSettings.insert("gmt",420);tzState.insert("s",tzSettings);window.m_desired.insert("gmt",420);window.adoptState(tzState);
        auto *zone=qobject_cast<QComboBox *>(window.m_fields["gmt"]);
        if(!zone||zone->currentData().toInt()!=420||window.m_dirty.contains("gmt"))return 14;
        zone->setCurrentIndex(zone->findData(345));if(window.m_dirty.value("gmt")!="345")return 15;
        zone->setCurrentIndex(zone->findData(420));if(window.m_dirty.contains("gmt"))return 16;
        {QSettings profile(qEnvironmentVariable("BALLCLOCK_PROFILE_FILE"),QSettings::IniFormat);profile.setValue("profile",QJsonDocument(QJsonObject{{"gmt",416},{"font",1}}).toJson(QJsonDocument::Compact));profile.sync();}
        {MainWindow migrated;if(migrated.m_desired.value("gmt").toInt()!=420)return 17;}
        std::puts("PASS: UTC dropdown sends minutes (not index), supports quarter-hours, and migrates erroneous +06:56 profile to +07:00.");
        {FeedEditor feeds(QJsonObject{});auto *table=feeds.findChild<QTableWidget*>();if(!table||table->rowCount()!=18)return 18;
         qobject_cast<QCheckBox*>(table->cellWidget(0,1))->setChecked(true);qobject_cast<QSpinBox*>(table->cellWidget(0,2))->setValue(2);qobject_cast<QSpinBox*>(table->cellWidget(0,3))->setValue(7);
         auto *buttons=feeds.findChild<QDialogButtonBox*>();buttons->button(QDialogButtonBox::Save)->click();const auto rules=feeds.result.value("feedRules").toString().toLatin1();if(!feedRulesValid(rules.constData())||!feedRule(rules.constData()).enabled||feedRule(rules.constData()).every!=2||feedRule(rules.constData()).seconds!=7)return 19;}
        std::puts("PASS: actual desktop internet editor has 18 independent schedules and encodes interval/duration separately.");
        {ApSecurityDialog ap(false);auto *enabled=ap.findChild<QCheckBox*>("apProtected");auto *input=ap.findChild<QLineEdit*>("apPassword");auto *confirm=ap.findChild<QLineEdit*>("apPasswordConfirm");auto *save=ap.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save);
         enabled->setChecked(true);input->setText("short");confirm->setText("short");save->click();if(ap.result()==QDialog::Accepted)return 36;
         input->setText(" exact+&= secret ");confirm->setText("wrong");save->click();if(ap.result()==QDialog::Accepted)return 37;
         confirm->setText(input->text());save->click();if(ap.result()!=QDialog::Accepted||!ap.change||ap.password!=" exact+&= secret ")return 38;
         ApSecurityDialog keep(true);keep.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();if(keep.result()!=QDialog::Accepted||keep.change)return 39;
         ApSecurityDialog remove(true);remove.findChild<QCheckBox*>("apProtected")->setChecked(false);remove.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Save)->click();if(remove.result()!=QDialog::Accepted||!remove.change||!remove.password.isEmpty())return 40;
        }
        std::puts("PASS: AP password editor validates and confirms drafts, preserves significant spaces and distinguishes keep/remove without touching the router password.");
        {FeedEditor editor(QJsonObject{});int commands=0;editor.command=[&](QString){++commands;};
         auto *query=editor.findChild<QLineEdit*>("cityQuery");auto *button=editor.findChild<QPushButton*>("citySearch");auto *message=editor.findChild<QLabel*>("citySearchStatus");
         auto live=[](int id,const QString &error,bool ok){return QJsonObject{{"searchId",id},{"busy",-1},{"sources",QJsonArray{QJsonObject{},QJsonObject{},QJsonObject{},QJsonObject{{"error",error},{"ok",ok}}}}};};
         editor.updateLive(live(0,"low_memory",false));query->setText("Москва");button->click();editor.updateLive(live(0,"low_memory",false));if(button->isEnabled())return 31;
         editor.updateLive(live(1,"low_memory",false));if(!button->isEnabled()||!message->text().contains("памяти"))return 32;
         button->click();editor.updateLive(live(2,"",true));if(!button->isEnabled()||!message->text().contains("не найден"))return 33;
         button->click();editor.showFailure("error search");if(!button->isEnabled()||!message->text().contains("error search"))return 34;
         button->click();auto *timeout=editor.findChild<QTimer*>();QMetaObject::invokeMethod(timeout,"timeout",Qt::DirectConnection);if(!button->isEnabled()||commands!=4)return 35;
        }
        std::puts("PASS: city search ignores stale replies and shows nearby memory, empty-result, transport and timeout errors; retry remains available.");
        {QSettings profile(qEnvironmentVariable("BALLCLOCK_PROFILE_FILE"),QSettings::IniFormat);profile.setValue("profile",QByteArray("{}"));profile.sync();}
        {
            MainWindow styled;
            if(styled.m_tabs->count()!=6||qApp->palette().color(QPalette::Window)!=QColor("#0b1018"))return 20;
            const QStringList expected={"Циферблат","Свет","Время","Рисование","Сеть","Интернет"};
            for(int i=0;i<6;++i)if(styled.m_tabs->tabText(i)!=expected[i])return 21;
            if(!styled.m_tabs->widget(3)->isAncestorOf(styled.m_fields["drawSlot"])||!styled.m_tabs->widget(4)->isAncestorOf(styled.m_fields["ssid"]))return 22;
            const auto desired=styled.m_desired;const auto dirty=styled.m_dirty;
            const QString output=QCoreApplication::applicationDirPath()+"/ui-preview";QDir().mkpath(output);
            for(const QSize size:{QSize(680,760),QSize(1120,860),QSize(1440,900)}){
                styled.resize(size);styled.show();QApplication::processEvents();
                if(styled.width()!=size.width()){std::fprintf(stderr,"Style layout expanded %dpx viewport to %dpx\n",size.width(),styled.width());return 23;}
                if((size.width()<1020)!=(styled.m_workspaceLayout->direction()==QBoxLayout::TopToBottom))return 24;
                if(styled.m_sidebarScroll->horizontalScrollBar()->maximum()!=0)return 30;
                for(int page=0;page<6;++page){styled.m_tabs->setCurrentIndex(page);QApplication::processEvents();
                    auto *scroll=qobject_cast<QScrollArea*>(styled.m_tabs->widget(page));if(!scroll||scroll->horizontalScrollBar()->maximum()!=0){std::fprintf(stderr,"Horizontal overflow on page %d at %dpx\n",page,size.width());return 25;}
                    if(!styled.grab().save(output+QString("/page-%1-%2.png").arg(page).arg(size.width())))return 26;
                }
            }
            if(styled.m_desired!=desired||styled.m_dirty!=dirty)return 27;
            styled.m_tabs->setCurrentIndex(0);auto *toggle=qobject_cast<QCheckBox*>(styled.m_fields["blink"]);const bool checked=toggle->isChecked();
            QKeyEvent press(QEvent::KeyPress,Qt::Key_Space,Qt::NoModifier),release(QEvent::KeyRelease,Qt::Key_Space,Qt::NoModifier);
            QApplication::sendEvent(toggle,&press);QApplication::sendEvent(toggle,&release);if(toggle->isChecked()==checked)return 28;
            QApplication::sendEvent(toggle,&press);QApplication::sendEvent(toggle,&release);if(toggle->isChecked()!=checked)return 29;
            styled.hide();
        }
        std::puts("PASS: Android-matched palette, all six native Qt sections, narrow/wide adaptive layout, zero horizontal overflow, keyboard toggles, screenshot export and navigation without settings writes.");
        return 0;
    }
};
int main(int argc,char **argv) {
    QApplication app(argc,argv); QTemporaryDir profile;
    // Qt's offscreen platform does not discover Windows fonts automatically.
    for(const char *font:{"C:/Windows/Fonts/segoeui.ttf","C:/Windows/Fonts/segoeuib.ttf"})QFontDatabase::addApplicationFont(font);
    qputenv("BALLCLOCK_PROFILE_FILE",(profile.path()+"/profile.ini").toUtf8());
    return SettingsUiTest::run();
}
