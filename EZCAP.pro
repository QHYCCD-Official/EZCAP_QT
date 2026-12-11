##-------------------------------------------------
#
# Project created by QtCreator 2013-09-05T17:30:21
#
#-------------------------------------------------

QT       += core gui network websockets
win32{ QT += axcontainer }

TRANSLATIONS += language/lan_zh_cn.ts \
                language/lan_en_us.ts \
                language/lan_ja_jp.ts \
                language/lan_fr_fr.ts \
                language/lan_es_es.ts \
                language/lan_ru_ru.ts \
                language/lan_de_de.ts

RC_FILE   = myRc.rc

ICON = image/ezcap.icns

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = EZCAP
TEMPLATE = app

SOURCES += src/main.cpp \
    src/dllqhyccd.cpp \
    src/fpgaAccess.cpp \
    src/borderLayout.cpp \
    src/ezCap.cpp \
    src/mcpIpcServer.cpp \
    src/mcpStdioClient.cpp \
    src/pixelMagnifier.cpp \
    src/pixelHistogramWidget.cpp \
    src/cameraChooser.cpp \
    src/frameToolCal.cpp \
    src/frameToolCapCal.cpp \
    src/gpsTool.cpp \
    src/imgAnalyze.cpp \
    src/liveCapThread.cpp \
    src/mainMenu.cpp \
    src/planner.cpp \
    src/about.cpp \
    src/favorite.cpp \
    src/fitHeader.cpp \
    src/tempControl.cpp \
    src/delegate.cpp \
    src/managementMenu.cpp \
    src/disktools.cpp \
    src/phdLink.cpp \
    src/darkFrameTool.cpp \
    src/downloadPreThread.cpp \
    src/downloadCapThread.cpp \
    src/downloadFocThread.cpp \
    src/cfwControl.cpp \
    src/cfwSetup.cpp \
    src/outputdebug.cpp \
    src/readmode.cpp \
    src/threadProcessImage.cpp \
    src/threadTempControl.cpp \
    src/videoShowThread.cpp \
    src/msgclient.cpp \
    src/technicalsupport.cpp \
    src/toolBurst.cpp \
    src/threadBurstCapture.cpp \
    src/toolCorrectCenter.cpp \
    src/toolTrigger.cpp \
    src/otherCameraSetup.cpp \
    src/tools/upgrade/upgradeCenter.cpp \
    src/frameCalibration.cpp \
    src/highSpeedSaver.cpp \
    src/calibrationAccumulator.cpp \
    src/guardBuffer.cpp \
    src/calibrationNaming.cpp \
    src/tools/upgrade/fpgaUpgradeWorker.cpp \
    src/tools/upgrade/thpIapWorker.cpp \
    src/tools/upgrade/thpCyUsbTransport.cpp

HEADERS  += \
    include/frameHistogram.h \
    include/pixelHistogramWidget.h \
    include/imageDisplayLabel.h \
    include/liveImageViewport.h \
    include/dllqhyccd.h \
    include/fpgaAccess.h \
    include/ezCap.h \
    include/mcpIpcServer.h \
    include/mcpStdioClient.h \
    include/pixelMagnifier.h \
    include/borderLayout.h \
    include/cameraChooser.h \
    include/frameToolCal.h \
    include/frameToolCapCal.h \
    include/gpsTool.h \
    include/imgAnalyze.h \
    include/liveCapThread.h \
    include/mainMenu.h \
    include/fitsio.h \
    include/fitsio2.h \
    include/longnam.h \
    include/tempControl.h \
    include/planner.h \
    include/fitHeader.h \
    include/favorite.h \
    include/about.h \
    include/delegate.h \
    #include/qhyccdStatus.h \
    include/managementMenu.h \
    include/disktools.h \
    #include/qhyccd.h \
    #include/qhyccdcamdef.h \
    #include/qhyccderr.h\
    include/qhyccdstruct.h \
    include/phdLink.h \
    #include/dithercontrol.h \
    include/darkFrameTool.h \
    include/downloadPreThread.h \
    include/downloadCapThread.h \
    include/downloadFocThread.h \
    include/myStruct.h \
    include/cfwControl.h \
    include/cfwSetup.h \
    include/outputdebug.h \
    include/readmode.h \
    include/threadProcessImage.h \
    include/threadTempControl.h \
    include/videoShowThread.h \
    include/msgclient.h \
    include/technicalsupport.h \
    include/toolBurst.h \
    include/threadBurstCapture.h \
    include/toolCorrectCenter.h \
    include/toolTrigger.h \
    include/windowsTimerResolution.h \
    include/otherCameraSetup.h \
    include/tools/upgrade/upgradeCenter.h \
    include/frameCalibration.h \
    include/highSpeedSaver.h \
    include/calibrationAccumulator.h \
    include/guardBuffer.h \
    include/calibrationNaming.h \
    include/tools/upgrade/fpgaUpgradeWorker.h \
    include/tools/upgrade/thpIapWorker.h \
    include/tools/upgrade/thpCyUsbTransport.h

FORMS    += \
    ui/ezCap.ui \
    ui/cameraChooser.ui \
    ui/frameToolCal.ui \
    ui/frameToolCapCal.ui \
    ui/gpstool.ui \
    ui/imgAnalyze.ui \
    ui/otherCameraSetup.ui \
    ui/tempControl.ui \
    ui/planner.ui \
    ui/fitHeader.ui \
    ui/favorite.ui \
    ui/about.ui \
    ui/managementMenu.ui \
    ui/phdLink.ui \
    ui/darkFrameTool.ui \
    ui/cfwControl.ui \
    ui/cfwSetup.ui \
    ui/readmode.ui \
    ui/technicalsupport.ui \
    ui/toolBurst.ui \
    ui/toolCorrectCenter.ui \
    ui/upgradeCenter.ui \
    ui/toolTrigger.ui

RESOURCES += \
    res.qrc

OTHER_FILES += \
    uac.manifest

INCLUDEPATH += include
unix:{
    INCLUDEPATH += /usr/local/include
#    INCLUDEPATH += /usr/local/Cellar/libusb/1.0.20/include

    LIBS += -L/usr/local/lib -lqhyccd
    LIBS += -L/usr/local/lib -lopencv_imgproc -lopencv_highgui -lopencv_core -lopencv_imgcodecs -lopencv_video -lopencv_videoio
    LIBS += -L/usr/lib/aarch64-linux-gnu -lusb-1.0 -lcfitsio
}

win32: {
    DEPLOY_SCRIPT = $$PWD/script/deploy_qt_runtime.bat
    LIBS += -lsetupapi

    contains(QT_ARCH, i386) {
        INCLUDEPATH += -I$$PWD/include

        #LIBS += -L../EZCAP_Qt/winlib/x86 -lqhyccd
        LIBS += -L$$PWD/winlib/x86 -lopencv_core3416
        LIBS += -L$$PWD/winlib/x64 -lopencv_core3416    -lopencv_highgui3416 -lopencv_imgcodecs3416
        LIBS += -L$$PWD/winlib/x64 -lopencv_imgproc3416 -lopencv_video3416   -lopencv_videoio3416
        LIBS += -L$$PWD/winlib/x86 -lcfitsio
    } else {
        INCLUDEPATH += -I$$PWD/include

        #LIBS += -L../EZCAP_Qt/winlib/x64 -lqhyccd
        LIBS += -L$$PWD/winlib/x64 -lopencv_core3416    -lopencv_highgui3416 -lopencv_imgcodecs3416
        LIBS += -L$$PWD/winlib/x64 -lopencv_imgproc3416 -lopencv_video3416   -lopencv_videoio3416
        LIBS += -L$$PWD/winlib/x64 -lcfitsio
#        LIBS += -L"/usr/local/lib" -lusb-1.0
    }

    # Deploy into the real output dir (shadow builds put the exe in <build>/release)
    # and copy the matching MinGW runtime DLLs next to it, otherwise a double-clicked
    # exe picks up whatever libstdc++ happens to be first on PATH and dies on ABI mismatch.
    DEPLOY_BASE = $$OUT_PWD
    !isEmpty(DESTDIR): DEPLOY_BASE = $$DESTDIR
    DEPLOY_OUT_DIR = $$DEPLOY_BASE
    DEPLOY_OUT_DIR_DEBUG = $$DEPLOY_BASE
    contains(CONFIG, debug_and_release) {
        DEPLOY_OUT_DIR = $$DEPLOY_BASE/release
        DEPLOY_OUT_DIR_DEBUG = $$DEPLOY_BASE/debug
    }
    DEPLOY_OUT_DIR = $$shell_path($$DEPLOY_OUT_DIR)
    DEPLOY_OUT_DIR_DEBUG = $$shell_path($$DEPLOY_OUT_DIR_DEBUG)
    DEPLOY_QT_BIN = $$shell_path($$[QT_INSTALL_BINS])

    CONFIG(release, debug|release):QMAKE_POST_LINK += cmd /c call \"$$DEPLOY_SCRIPT\" release \"target=$$DEPLOY_OUT_DIR\" \"qtbin=$$DEPLOY_QT_BIN\"
    CONFIG(debug, debug|release):QMAKE_POST_LINK += cmd /c call \"$$DEPLOY_SCRIPT\" debug \"target=$$DEPLOY_OUT_DIR_DEBUG\" \"qtbin=$$DEPLOY_QT_BIN\"
}

release: {
    DEFINES += QT_NO_WARNING_OUTPUT\
    QT_NO_DEBUG_OUTPUT
#   CONFIG += console
}

