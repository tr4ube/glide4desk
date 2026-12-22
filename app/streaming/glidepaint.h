#pragma once
#include "glidebars.h"
#include <QImage>
#include <QPainter>
#include <QFontMetrics>
#include <QLinearGradient>

namespace Glide {
// Two equally sized strips in a single small upload. No video pixels are read.
inline QImage paintBars(int width, int h, const QByteArray& bytes, int output,
                        int fps, int rtt, int jitter, bool poor) {
    const auto obj = QJsonDocument::fromJson(bytes).object();
    const auto screens = obj.value("screens").toArray();
    if (screens.size() < 2 || screens.size() > 3 || h < 28 || width < 760) return {};
    int active = -1;
    for (int i = 0; i < screens.size(); ++i)
        if (screens[i].toObject().value("id").toInt() == output) active = i;
    if (active < 0) return {};
    const auto current = screens[active].toObject();
    QImage image(width, h*2, QImage::Format_RGBA8888);
    image.fill(QColor("#171624"));
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const double scale = qMin(h/60.,width/1360.);
    const double w = width/scale;
    p.scale(scale,scale);
    const double band = h/scale;
    const double top = band/2, bottom = band+top;
    const QColor ink("#20192b"), muted("#b6b0cd"), white("#f6f3fe"), rose("#ffb6d7"),
                 mint("#89e1cf"), pill("#322d44"), amber("#ffc18d");
    auto rect = [&](double x,double y,double length,double height,QColor color) {
        p.setBrush(color);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(x,y-height/2,length,height),qMin(length,height)/2,qMin(length,height)/2);
    };
    auto text = [&](double x,double y,double length,QString str,QColor color,int size=16,bool center=false) {
        QFont font(QStringLiteral("Segoe UI"));
        font.setPixelSize(size);
        font.setWeight(QFont::DemiBold);
        p.setFont(font);
        p.setPen(color);
        p.drawText(QRectF(x,y-19,length,38),Qt::AlignVCenter | (center ? Qt::AlignHCenter : Qt::AlignLeft),
                   QFontMetrics(font).elidedText(str,Qt::ElideRight,int(length)));
    };
    auto dot = [&](double x,double y,QColor color) { rect(x-4,y,8,8,color); };
    QLinearGradient wash(0,0,w,0);
    wash.setColorAt(0,QColor("#282039"));
    wash.setColorAt(.5,QColor("#191927"));
    wash.setColorAt(1,QColor("#1d2231"));
    p.fillRect(QRectF(0,0,w,band),wash);
    dot(28,top,mint);
    text(43,top,118,"REMOTE",white,16);
    const auto dark = obj.value("dark").toString();
    const bool alert = dark=="degraded";
    rect(137,top,154,31,alert ? QColor("#792740") : pill);
    text(137,top,154,alert ? "暗転に異常" : dark=="requested" ? "暗転リクエスト中" : "暗転未確認",
         alert ? white : dark=="requested" ? rose : amber,14,true);
    const double start = (w-screens.size()*92-104)/2;
    for (int i=0;i<screens.size();++i) {
        const double x=start+92*i;
        const bool selected=i==active;
        rect(x,top,84,36,selected ? rose : pill);
        QString name=i==0 ? "左" : i==screens.size()-1 ? "右" : "中央";
        text(x,top,84,QString("0%1  %2").arg(i+1).arg(name),selected ? ink : muted,16,true);
        if (screens[i].toObject().value("urgent").toBool()) dot(x+78,top-14,amber);
    }
    const int ws=current.value("ws").toInt();
    text(start+screens.size()*92+14,top,99,QString("WS  %1").arg(ws),white,18);
    text(w-384,top,95,fps ? QString("%1 FPS").arg(fps) : "– FPS",white);
    text(w-285,top,105,rtt ? QString("%1 ms").arg(rtt) : "– ms",white);
    text(w-188,top,110,rtt ? QString("± %1 ms").arg(jitter) : "–",muted,14);
    for (int i=0;i<4;++i)
        rect(w-65+i*10,top+8-i*2.5,6,7+i*5,(poor && i>0) || !rtt ? pill : poor ? amber : mint);
    text(24,bottom,105,"WORKSPACE",muted,14);
    const auto spaces=current.value("spaces").toArray();
    int first=0;
    for (int i=0;i<spaces.size();++i)
        if (spaces[i].toInt()==ws) first=qMax(0,qMin(i-3,int(spaces.size())-7));
    for (int i=first;i<spaces.size() && i<first+7;++i) {
        const int index=spaces[i].toInt();
        const double x=142+43*(i-first);
        rect(x,bottom,37,33,index==ws ? mint : pill);
        text(x,bottom,37,QString::number(index),index==ws ? ink : white,15,true);
    }
    const double length=(w-775)/(screens.size()-1);
    int n=0;
    for (int i=0;i<screens.size();++i) {
        if (i==active) continue;
        const auto other=screens[i].toObject();
        const double x=464+length*n++;
        rect(x,bottom,36,29,pill);
        text(x,bottom,36,QString("0%1").arg(i+1),rose,14,true);
        const auto app = other.value("apps").toString();
        rect(x+48,bottom,28,28,i==0 ? QColor("#41344b") : QColor("#233e43"));
        text(x+48,bottom,28,app=="空き" ? "–" : app.left(1).toUpper(),i==0 ? rose : mint,14,true);
        text(x+86,bottom,length-98,app,white,15);
    }
    rect(w-286,bottom,132,32,pill);
    text(w-286,bottom,132,"Ctrl + Alt + M",rose,15,true);
    text(w-138,bottom,122,"画面マップ",muted,15);
    p.end();
    return image;
}
}
