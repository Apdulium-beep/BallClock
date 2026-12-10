#pragma once
#include <QDialog>
#include <QVBoxLayout>
#include <QFormLayout>
#include <QTableWidget>
#include <QHeaderView>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QPushButton>
#include <QLabel>
#include <QScrollArea>
#include <QDialogButtonBox>
#include <QJsonObject>
#include <QJsonArray>
#include <functional>
#include <QTimer>
#include "feedcodec.h"

inline QStringList feedLabels(){return {"Температура","Ощущается","Давление, мм рт. ст.","Влажность","Ветер, м/с","Погодные условия","Минимум сегодня","Максимум сегодня","Дата","День недели","Восход","Закат","Валюта 1 → RUB","Валюта 2 → RUB","Валюта 3 → RUB","Крипто 1","Крипто 2","Крипто 3"};}
inline QStringList feedSettingKeys(){return {"netData","netAutoTZ","feedNight","feedStale","coinRub","location","place","fiat0","fiat1","fiat2","coin0","coin1","coin2","weatherMin","fxMin","cryptoMin","feedRules"};}
class FeedEditor : public QDialog {
 QMap<QString,QWidget*> fields;QTableWidget *table;QLabel *status,*searchStatus;QLineEdit *query;QComboBox *places;QPushButton *search;QJsonArray lastCities;QTimer *searchTimeout;bool searching=false,sawSearchBusy=false;
 public:
  int liveSearchId=-1,requestSearchId=-1;
 QJsonObject result;
 std::function<void(QString)> command;
 explicit FeedEditor(const QJsonObject &s,QWidget *parent=nullptr):QDialog(parent){
  setWindowTitle("Автономные интернет-экраны");resize(800,850);auto *outer=new QVBoxLayout(this);auto *scroll=new QScrollArea;scroll->setWidgetResizable(true);auto *body=new QWidget;scroll->setWidget(body);outer->addWidget(scroll);auto *layout=new QVBoxLayout(body);auto *form=new QFormLayout;layout->addLayout(form);
  auto *note=new QLabel("Нужен роутер 2,4 ГГц: выключите «Без роутера» в разделе Wi-Fi и примените подключение. Точка BallClock останется доступна. Загрузку выполняют сами часы; ПК/телефон можно закрыть. Длинные значения — бегущая строка.");note->setWordWrap(true);layout->addWidget(note);
  for(auto pair:{qMakePair("netData","Интернет-экраны включены"),qMakePair("netAutoTZ","Часовой пояс по выбранному городу"),qMakePair("feedNight","Показывать экраны в ночном режиме"),qMakePair("feedStale","Показывать старый кэш с отметкой OLD"),qMakePair("coinRub","Криптовалюты в RUB (иначе USD)")}){auto *b=new QCheckBox;b->setChecked(s.value(pair.first).toInt());fields[pair.first]=b;form->addRow(QString::fromUtf8(pair.second),b);}
   auto *searchRow=new QWidget;auto *searchLayout=new QHBoxLayout(searchRow);searchLayout->setContentsMargins(0,0,0,0);query=new QLineEdit;query->setObjectName("cityQuery");query->setPlaceholderText("Город, например Красноярск");search=new QPushButton("Найти через часы");search->setObjectName("citySearch");searchLayout->addWidget(query);searchLayout->addWidget(search);form->addRow("Поиск города (Open-Meteo)",searchRow);
   searchStatus=new QLabel("Введите город и нажмите «Найти через часы».");searchStatus->setObjectName("citySearchStatus");searchStatus->setWordWrap(true);searchStatus->setTextFormat(Qt::PlainText);form->addRow(searchStatus);
   searchTimeout=new QTimer(this);searchTimeout->setSingleShot(true);searchTimeout->setInterval(90000);connect(searchTimeout,&QTimer::timeout,this,[this]{endSearch("Часы не завершили поиск. Проверьте соединение и повторите запрос.");});
  places=new QComboBox;form->addRow("Результаты поиска",places);
  for(auto pair:{qMakePair("place","Название места"),qMakePair("location","Координаты: широта,долгота")}){auto *v=new QLineEdit(s.value(pair.first).toString());v->setMaxLength(pair.first==QString("place")?64:31);fields[pair.first]=v;form->addRow(QString::fromUtf8(pair.second),v);}
   connect(search,&QPushButton::clicked,this,[this]{if(searching)return;const auto text=query->text().trimmed();const auto bytes=text.toUtf8();bool invalid=bytes.size()<2||bytes.size()>64;for(auto c:text)if(c.unicode()<32)invalid=true;if(invalid){searchStatus->setText("Введите название города: от 2 до 64 байт UTF-8, без управляющих символов.");return;}if(!command){searchStatus->setText("Нет соединения с часами.");return;}searching=true;sawSearchBusy=false;search->setEnabled(false);places->clear();lastCities={};searchStatus->setText("Поиск начнётся после текущего экрана. Ожидание ответа — до 90 секунд.");searchTimeout->start();command("feed search "+text);});
   connect(search,&QPushButton::pressed,this,[this]{if(!searching)requestSearchId=liveSearchId;});
   connect(query,&QLineEdit::returnPressed,search,&QPushButton::click);
  connect(places,&QComboBox::activated,this,[this](int i){if(i>=0&&i<lastCities.size()){auto city=lastCities[i].toObject();qobject_cast<QLineEdit*>(fields["place"])->setText(city.value("name").toString());qobject_cast<QLineEdit*>(fields["location"])->setText(city.value("location").toString());}});
  for(int i=0;i<3;++i)for(bool coin:{false,true}){QString key=(coin?"coin":"fiat")+QString::number(i);auto *v=new QComboBox;v->addItems(coin?QStringList{"BTC","ETH","SOL","LTC","XRP","DOGE","ADA","DOT","AVAX","LINK","BCH"}:QStringList{"USD","EUR","CNY","GBP","JPY","KZT","TRY","BYN","CHF","AED","RUB"});v->setEditable(!coin);v->setCurrentText(s.value(key).toString(coin?(i==0?"BTC":i==1?"ETH":"SOL"):(i==0?"USD":i==1?"EUR":"CNY")));fields[key]=v;form->addRow((coin?"Криптовалюта ":"Валюта ")+QString::number(i+1),v);}
  for(auto pair:{qMakePair("weatherMin","Загрузка погоды, минут"),qMakePair("fxMin","Загрузка валют, минут"),qMakePair("cryptoMin","Загрузка крипто, минут")}){auto *v=new QSpinBox;v->setRange(pair.first==QString("fxMin")?60:5,1440);v->setValue(s.value(pair.first).toInt(pair.first==QString("fxMin")?240:15));fields[pair.first]=v;form->addRow(QString::fromUtf8(pair.second),v);}
  table=new QTableWidget(FEED_COUNT,6);table->setMinimumHeight(280);table->setHorizontalHeaderLabels({"Экран","Вкл.","Каждые, мин","Длится, сек","Последнее значение","Проверка"});table->verticalHeader()->hide();table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);table->horizontalHeader()->setSectionResizeMode(4,QHeaderView::Stretch);layout->addWidget(table,1);
  QByteArray rules=s.value("feedRules").toString().toLatin1();if(!feedRulesValid(rules.constData()))rules=FEED_DEFAULT_RULES_TEXT;
  const auto labels=feedLabels();for(int i=0;i<FEED_COUNT;++i){auto r=feedRule(rules.constData()+6*i);table->setItem(i,0,new QTableWidgetItem(labels[i]));auto *enabled=new QCheckBox;enabled->setChecked(r.enabled);table->setCellWidget(i,1,enabled);auto *every=new QSpinBox;every->setRange(1,1440);every->setValue(r.every);table->setCellWidget(i,2,every);auto *duration=new QSpinBox;duration->setRange(3,60);duration->setValue(r.seconds);table->setCellWidget(i,3,duration);table->setItem(i,4,new QTableWidgetItem("—"));auto *show=new QPushButton("10 секунд");table->setCellWidget(i,5,show);connect(show,&QPushButton::clicked,this,[this,i]{if(command)command("feed show "+QString::number(i));});}
  auto *refresh=new QPushButton("Обновить данные сейчас (с ограничением частоты)");layout->addWidget(refresh);connect(refresh,&QPushButton::clicked,this,[this]{if(command)command("feed refresh");});
  status=new QLabel;status->setWordWrap(true);status->setTextFormat(Qt::PlainText);layout->addWidget(status);
  auto *attribution=new QLabel("Погода и геопоиск: <a href='https://open-meteo.com/'>Open-Meteo</a> (CC BY 4.0; бесплатный API только для некоммерческого использования). Валюты: <a href='https://www.cbr-xml-daily.ru/'>Курсы валют, API</a> / ЦБ РФ, обычно раз в сутки. Крипто: <a href='https://www.kraken.com/'>Kraken</a>, последняя сделка, не инвестиционная рекомендация. Поиск отправляет название города, погода — координаты; курсы — выбранные символы.");attribution->setWordWrap(true);attribution->setOpenExternalLinks(true);layout->addWidget(attribution);
  auto *buttons=new QDialogButtonBox(QDialogButtonBox::Save|QDialogButtonBox::Cancel);layout->addWidget(buttons);connect(buttons,&QDialogButtonBox::rejected,this,&QDialog::reject);connect(buttons,&QDialogButtonBox::accepted,this,[this]{
   result={};for(auto it=fields.begin();it!=fields.end();++it){if(auto *v=qobject_cast<QCheckBox*>(it.value()))result[it.key()]=v->isChecked()?1:0;else if(auto *v=qobject_cast<QLineEdit*>(it.value()))result[it.key()]=v->text().trimmed();else if(auto *v=qobject_cast<QComboBox*>(it.value()))result[it.key()]=v->currentText().trimmed().toUpper();else if(auto *v=qobject_cast<QSpinBox*>(it.value()))result[it.key()]=v->value();}
   if(!feedLocationValid(result.value("location").toString().toLatin1().constData())||result.value("place").toString().toUtf8().size()>64){status->setText("Проверьте координаты и название места (до 64 байт UTF-8).");return;}
   for(int i=0;i<3;++i)if(!feedCurrencyValid(result.value("fiat"+QString::number(i)).toString().toLatin1().constData())){status->setText("Код валюты — три латинские буквы, например USD.");return;}
   QString rules;for(int i=0;i<FEED_COUNT;++i)rules+=QString("%1%2%3").arg(qobject_cast<QCheckBox*>(table->cellWidget(i,1))->isChecked()?1:0).arg(qobject_cast<QSpinBox*>(table->cellWidget(i,2))->value(),3,16,QChar('0')).arg(qobject_cast<QSpinBox*>(table->cellWidget(i,3))->value(),2,16,QChar('0'));result["feedRules"]=rules;accept();
  });
 }
  void updateLive(const QJsonObject &f){
   liveSearchId=f.value("searchId").toInt(-1);
  const auto values=f.value("values").toArray();for(int i=0;i<FEED_COUNT;++i)table->item(i,4)->setText(i<values.size()&&!values[i].isNull()?values[i].toString():"Нет данных");
  QString text=f.value("status").toString()+QString(" · запрос %1 · TLS %2 мс").arg(f.value("busy").toInt(-1)).arg(f.value("connectMs").toInt());const auto src=f.value("sources").toArray();const QStringList names={"Погода","Валюты","Крипто","Поиск"};for(int i=0;i<src.size()&&i<4;++i){auto o=src[i].toObject();text+=QString("\n%1: %2, возраст %3 мин · %4").arg(names[i]).arg(o.value("ok").toBool()?"есть кэш":"нет данных").arg(o.value("age").toInt()/60).arg(o.value("error").toString());if(o.value("day").toInt())text+=" · дата ЦБ "+QString::number(o.value("day").toInt());}status->setText(text);
   if(searching&&liveSearchId>=0&&liveSearchId==requestSearchId)return; // Ignore state replies issued before this search was accepted.
   if(searching&&liveSearchId>=0&&liveSearchId!=requestSearchId)sawSearchBusy=true;
   const auto next=f.value("cities").toArray();if(next!=lastCities){lastCities=next;places->clear();for(auto c:next)places->addItem(c.toObject().value("name").toString());places->setCurrentIndex(-1);}
   if(searching){const auto source=src.size()>3?src[3].toObject():QJsonObject{};const QString error=source.value("error").toString();const bool busy=f.value("busy").toInt(-1)==3||error=="loading"||error=="queued";if(busy){sawSearchBusy=true;searchStatus->setText("Часы ищут город через Open-Meteo…");}else if(sawSearchBusy&&source.value("ok").toBool()){endSearch(next.isEmpty()?"Город не найден. Попробуйте другое название.":QString("Найдено городов: %1. Выберите нужный в списке ниже.").arg(next.size()));}else if(!error.isEmpty()&&error!="not_loaded"&&error!="cached"&&!source.value("ok").toBool()){endSearch(error=="low_memory"?"Часам не хватает памяти для защищённого HTTPS-запроса. Требуется исправление прошивки.":"Поиск не выполнен часами: "+error);}else if(f.value("status")=="wifi_required"||f.value("status")=="time_required"){endSearch("Подключите часы к роутеру и синхронизируйте время.");}}
 }
  void endSearch(const QString &text){searching=false;searchTimeout->stop();search->setEnabled(true);searchStatus->setText(text);}
  void showMessage(const QString &text){status->setText(text);if(searching)searchStatus->setText(text);}
  void showFailure(const QString &text){status->setText(text);if(searching)endSearch("Поиск не выполнен: "+text);}
};
