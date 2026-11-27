TEMPLATE = app
CONFIG += thread release c++11
TARGET = MyVoip

QT += core gui widgets network

win32 {
  DEFINES += PJ_WIN32=1 PJ_M_I386=1 _CRT_SECURE_NO_WARNINGS

  INCLUDEPATH += ../../../pjlib/include \
                 ../../../pjlib-util/include \
                 ../../../pjnath/include \
                 ../../../pjmedia/include \
                 ../../../pjsip/include \
                 D:/sdl2/include

  # 合并后的 pjproject 静态库（Release /MD）
  LIBS += ../../../lib/libpjproject-i386-Win32-vc14-Release.lib

  # openh264 视频编码器
  LIBS += -L../../../lib -lopenh264

  LIBS += -LD:/sdl2/lib/x86 -lSDL2 \
          strmiids.lib Iphlpapi.lib dsound.lib dxguid.lib netapi32.lib \
          mswsock.lib ws2_32.lib odbc32.lib odbccp32.lib ole32.lib \
          user32.lib gdi32.lib advapi32.lib oleaut32.lib winmm.lib

  # 源码是 UTF-8，避免中文乱码
  msvc: QMAKE_CXXFLAGS += /utf-8
} else {
  LIBS += $$system(make -f pj-pkgconfig.mak ldflags)
  QMAKE_CXXFLAGS += $$system(make --silent -f pj-pkgconfig.mak cflags)
}

HEADERS += \
    MainWindow.h \
    VoiPEngine.h \
    CallHistory.h \
    RingTone.h \
    VideoHost.h \
    IncomingCallDialog.h

SOURCES += \
    main.cpp \
    MainWindow.cpp \
    VoiPEngine.cpp \
    CallHistory.cpp \
    RingTone.cpp \
    VideoHost.cpp \
    IncomingCallDialog.cpp

RESOURCES += app.qrc
