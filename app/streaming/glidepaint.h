#pragma once
#include "glidebars.h"
#include <QImage>
#include <QPainter>
#include <QFontMetrics>
#include <QLinearGradient>
#include <QPainterPath>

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
    image.fill(Qt::white);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    const double scale = qMin(h/60.,width/1360.);
    const double w = width/scale;
    p.scale(scale,scale);
    const double band = h/scale;
    const double top = band/2, bottom = band+top;
    const QColor ink("#193957"), blue("#077bab"), cyan("#20c4eb"),
                 white("#ffffff"), yellow("#ffed76"), coral("#e04b65");
    auto chip = [&](double x,double y,double length,double height,QColor fill,double radius=6.) {
        p.setBrush(fill);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(x,y-height/2,length,height),radius,radius);
    };
    auto text = [&](double x,double y,double length,QString str,QColor fg,int size=16,bool numeric=false) {
        QFont font(QStringLiteral("Segoe UI"));
        font.setPixelSize(size);
        font.setWeight(numeric ? QFont::Black : QFont::Bold);
        font.setItalic(numeric);
        p.setFont(font);
        p.setPen(fg);
        p.drawText(QRectF(x,y-18,length,36),Qt::AlignCenter,
                   QFontMetrics(font).elidedText(str,Qt::ElideRight,int(length)));
    };
    auto slash = [&](double x,double y,double width,double height,QColor fill) {
        p.save();
        p.translate(x,y);
        p.shear(-.24,0);
        chip(0,0,width,height,fill,2);
        p.restore();
    };
    auto star = [&](double x,double y,double r,QColor fill) {
        QPainterPath path;
        path.moveTo(x,y-r);
        path.quadTo(x+1,y-1,x+r,y);
        path.quadTo(x+1,y+1,x,y+r);
        path.quadTo(x-1,y+1,x-r,y);
        path.quadTo(x-1,y-1,x,y-r);
        p.fillPath(path,fill);
    };

    // Paint each margin independently so no ornament can cross into the video.
    for (int edge=0;edge<2;++edge) {
        p.save();
        p.translate(0,edge*band);
        p.setClipRect(QRectF(0,0,w,band));
        QLinearGradient sky(0,0,w,band);
        sky.setColorAt(0,edge ? "#f8fdff" : "#bfeeff");
        sky.setColorAt(.5,"#f5fcff");
        sky.setColorAt(1,edge ? "#caefff" : "#d9f7ff");
        p.fillRect(QRectF(0,0,w,band),sky);
        for (int i=0;i<28;++i) for (int j=0;j<9;++j) {
            const double x=10+i*10-j*2;
            chip(edge ? w-x : x,5+j*10,2,2,QColor(32,157,217,75-i*2),1);
        }
        p.translate(edge ? w : 0,band/2);
        if (edge) p.scale(-1,1);
        slash(-32,0,126,band*2,QColor(59,190,244,85));
        slash(105,0,12,band*2,white);
        slash(132,0,41,band*2,QColor(255,255,255,130));
        slash(172,0,3,band*2,QColor(45,185,233,120));
        p.setPen(QPen(QColor(255,255,255,195),2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(61,0),48,48);
        p.drawEllipse(QPointF(61,0),38,38);
        star(60,0,16,white);
        star(82,-11,6,blue);
        star(40,13,5,yellow);
        p.restore();
    }
    p.fillRect(QRectF(0,band-2,w,2),QColor("#83dbf5"));
    p.fillRect(QRectF(0,band,w,2),QColor("#83dbf5"));

    const double start = (w-screens.size()*126)/2;
    for (int i=0;i<screens.size();++i) {
        const double x=start+126*i;
        const bool selected=i==active;
        p.save();
        p.translate(x,top);
        p.shear(-.20,0);
        chip(1,3,116,40,QColor(29,97,141,35));
        chip(0,0,116,40,selected ? ink : white);
        if (selected) chip(5,0,5,26,yellow,2);
        p.restore();
        const QString name=i==0 ? "左" : i==screens.size()-1 ? "右" : "中央";
        text(x+12,top-1,41,QString("0%1").arg(i+1),selected ? yellow : blue,22,true);
        text(x+49,top,58,name,selected ? white : ink,16);
        if (screens[i].toObject().value("urgent").toBool()) chip(x+103,top-15,10,10,coral,5);
    }
    if (obj.value("dark").toString()=="degraded") {
        chip(188,top,150,32,QColor("#b72948"));
        text(188,top,150,"暗転に異常",white,15);
    }
    // Remote Mode and physical dimming are independent. Only show a fault.
    const double right=w-269;
    text(right,top,88,fps ? QString("%1 FPS").arg(fps) : "– FPS",ink);
    slash(right+94,top,2,18,QColor("#93cce0"));
    text(right+102,top,92,rtt ? QString("%1 ms").arg(rtt) : "– ms",ink);
    const bool unstable = poor || (rtt && jitter>30);
    for (int i=0;i<4;++i)
        chip(w-63+i*9,top+7-i*2.5,6,7+i*5,!rtt || (unstable && i>0) ?
             QColor("#a1cfdd") : unstable ? coral : blue,2);

    const int ws=current.value("ws").toInt();
    const auto spaces=current.value("spaces").toArray();
    int first=0;
    for (int i=0;i<spaces.size();++i)
        if (spaces[i].toInt()==ws) first=qMax(0,qMin(i-4,int(spaces.size())-9));
    const int shown=qMin(9,int(spaces.size()));
    const double origin=(w-168-shown*24)/2;
    text(origin,bottom,134,"ワークスペース",ink,16);
    text(origin+132,bottom-1,36,QString::number(ws),blue,22,true);
    for (int i=0;i<shown;++i) {
        const bool selected=spaces[first+i].toInt()==ws;
        slash(origin+180+i*24,bottom,16,selected ? 20 : 8,selected ? cyan : QColor("#acd6e7"));
    }
    p.end();
    return image;
}
}
