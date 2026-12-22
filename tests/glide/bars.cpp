#include "../../app/streaming/glidepaint.h"
#include <QGuiApplication>
#include <cassert>

int main(int argc, char** argv) {
    QGuiApplication app(argc, argv);
    using namespace Glide;
    const QByteArray sample=R"({"dark":"requested","screens":[{"id":3,"ws":2,"apps":"Firefox  +2"},{"id":1,"ws":3,"spaces":[1,2,3,4,5]},{"id":2,"ws":1,"apps":"Discord  +1","urgent":true}]})";
    BarReader reader;
    int offered=0;
    auto ask=[&](){ ++offered; };
    assert(reader.feed("*+A",ask)=='A');
    assert(reader.feed("*+a@",ask)=='a');
    for (char byte:sample) assert(!reader.feed(QByteArray(1,byte),ask));
    assert(reader.feed("\n+C",ask)=='C' && offered==1 && remoteMode.load() && getInfo()==sample);
    assert(reader.feed("-B",ask)=='B' && !remoteMode.load());
    assert(paintBars(1920,0,sample,1,0,0,0,false).isNull());
    assert(paintBars(1920,27,sample,1,0,0,0,false).isNull());
    assert(paintBars(1920,60,"{}",1,0,0,0,false).isNull());
    auto bars=paintBars(1920,60,sample,1,30,24,3,false);
    assert(bars.width()==1920 && bars.height()==120);
    assert(bars.pixelColor(0,0) != bars.pixelColor(0,119));
    assert(bars==paintBars(1920,60,QByteArray(sample).replace("requested","off"),1,30,24,3,false));
    assert(bars!=paintBars(1920,60,QByteArray(sample).replace("requested","degraded"),1,30,24,3,false));
    assert(bars!=paintBars(1920,60,sample,3,30,24,3,false));
    if (argc>1) assert(bars.save(argv[1]));
    assert(!paintBars(900,32,sample,3,22,180,5,true).isNull());
    reader.feed("@"+QByteArray(8193,'a'),ask);
    assert(reader.failed);
}
