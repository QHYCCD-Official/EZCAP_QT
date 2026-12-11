#include "frameToolCal.h"
#include "ui_frameToolCal.h"
#include <QDir>
#include <QStandardPaths>
#include <QCoreApplication>
#include <QFileDialog>
#include <QMessageBox>
#include "fitHeader.h"
#include "myStruct.h"

#include <QFileInfo>
#include <QFile>
#include "opencv2/imgcodecs.hpp"
#include "mainMenu.h"

FrameToolCal *frameToolCal_dialog;

/* 三个 Select 按钮的默认目录：程序目录下的 Black / Flat / Bias（不存在则创建） */
static QString calibrationCaptureDir(const QString &sub)
{
    const QString path = QCoreApplication::applicationDirPath() + "/" + sub;

    if(!QDir(path).exists())
        QDir().mkpath(path);

    return QDir::toNativeSeparators(path);
}

/*
 * 读取一张校正帧（FIT / TIF / TIFF / PNG / RAW），并校验它与当前相机帧格式一致。
 * RAW 不含尺寸信息，只能按"当前帧格式"算出的字节数和文件大小比对。
 * dst 由调用方按当前帧大小分配。
 */
static bool loadCalibrationFrame(const QString &path, uint8_t *dst, QString &error)
{
    const QString suffix = QFileInfo(path).suffix().toLower();

    if(suffix == "fit" || suffix == "fits")
    {
        uint32_t w = 0, h = 0, b = 0, c = 0;
        if(fitHeader_dialog->FITRead_Common(path, &w, &h, &b, &c, dst) != 0)
        {
            error = QObject::tr("Can not read calibration frame: %1").arg(path);
            return false;
        }

        return true;
    }

    if(suffix == "raw")
    {
        const qint64 expected = (qint64)ix.FrameW * (qint64)ix.FrameH *
                                (qint64)ix.FrameC * (qint64)(ix.FrameB / 8);

        QFile file(path);
        if(expected <= 0 || !file.open(QIODevice::ReadOnly))
        {
            error = QObject::tr("Can not read calibration frame: %1").arg(path);
            return false;
        }

        if(file.size() != expected)
        {
            error = QObject::tr("RAW calibration frame does not match the current frame: %1\n"
                                "file %2 bytes, expect %3 bytes for %4x%5, %6-bit, %7 ch")
                    .arg(QFileInfo(path).fileName())
                    .arg(file.size()).arg(expected)
                    .arg(ix.FrameW).arg(ix.FrameH).arg(ix.FrameB).arg(ix.FrameC);
            return false;
        }

        const QByteArray raw = file.readAll();
        if(raw.size() != expected)
        {
            error = QObject::tr("Can not read calibration frame: %1").arg(path);
            return false;
        }

        memcpy(dst, raw.constData(), (size_t)expected);
        return true;
    }

    const cv::Mat image = cv::imread(QFile::encodeName(path).constData(), cv::IMREAD_UNCHANGED);
    if(image.empty())
    {
        error = QObject::tr("Can not read calibration frame: %1").arg(path);
        return false;
    }

    uint32_t bits = 0, channels = 0;
    if(image.type() == CV_8UC1)       { bits = 8;  channels = 1; }
    else if(image.type() == CV_8UC3)  { bits = 8;  channels = 3; }
    else if(image.type() == CV_16UC1) { bits = 16; channels = 1; }
    else if(image.type() == CV_16UC3) { bits = 16; channels = 3; }
    else
    {
        error = QObject::tr("Unsupported image format: %1").arg(path);
        return false;
    }

    if(image.cols != (int)ix.FrameW || image.rows != (int)ix.FrameH ||
       bits != ix.FrameB || channels != ix.FrameC)
    {
        error = QObject::tr("Calibration frame does not match the current frame: %1 (%2x%3, %4-bit, %5 ch)");
        error = error.arg(QFileInfo(path).fileName())
                .arg(image.cols).arg(image.rows).arg(bits).arg(channels);
        return false;
    }

    memcpy(dst, image.data, image.total() * image.elemSize());
    return true;
}

FrameToolCal::FrameToolCal(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::FrameToolCal)
{
    ui->setupUi(this);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);

    darkPath = "";
    flatPath = "";
    biasPath = "";
}

/* 把图像校正的启用状态同步到 Tools -> FrameCalibration 的勾选状态 */
void FrameToolCal::updateMenuState()
{
    if(mainMenuBar == NULL || mainMenuBar->actFrameToolCal == NULL)
        return;

    mainMenuBar->actFrameToolCal->setChecked(ix.darkCal || ix.frameCal);
}

FrameToolCal::~FrameToolCal()
{
    delete ui;
}

void FrameToolCal::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    if(event != nullptr && event->type() == QEvent::LanguageChange)
    {
        ui->retranslateUi(this);
    }
}

void FrameToolCal::on_rBtn_FrameCal_toggled(bool checked)
{
    if(checked)
    {
        ui->label_Dark->setEnabled(true);
        ui->label_Flat->setEnabled(true);
        ui->label_Bias->setEnabled(true);

        ui->lineEdit_Dark->setEnabled(true);
        ui->lineEdit_Flat->setEnabled(true);
        ui->lineEdit_Bias->setEnabled(true);

        ui->pBtn_SelectDark->setEnabled(true);
        ui->pBtn_SelectFlat->setEnabled(true);
        ui->pBtn_SelectBias->setEnabled(true);
    }
}

void FrameToolCal::on_rBtn_DarkCal_toggled(bool checked)
{
    if(checked)
    {
        ui->label_Dark->setEnabled(true);
        ui->label_Flat->setEnabled(false);
        ui->label_Bias->setEnabled(false);

        ui->lineEdit_Dark->setEnabled(true);
        ui->lineEdit_Flat->setEnabled(false);
        ui->lineEdit_Bias->setEnabled(false);

        ui->pBtn_SelectDark->setEnabled(true);
        ui->pBtn_SelectFlat->setEnabled(false);
        ui->pBtn_SelectBias->setEnabled(false);
    }
}

void FrameToolCal::on_pBtn_SelectDark_clicked()
{
    const QString dirPath = calibrationCaptureDir(QStringLiteral("Black"));

    QString filePath;
    filePath = QFileDialog::getOpenFileName(this, tr("Open"), dirPath, tr("Image Files(*.fit *.fits *.tif *.tiff *.png *.raw)"));
    if(!filePath.isEmpty())
    {
        darkPath = filePath;

        QFileInfo fi(filePath);
        ui->lineEdit_Dark->setText(fi.fileName());
    }
}

void FrameToolCal::on_pBtn_SelectFlat_clicked()
{
    const QString dirPath = calibrationCaptureDir(QStringLiteral("Flat"));

    QString filePath;
    filePath = QFileDialog::getOpenFileName(this, tr("Open"), dirPath, tr("Image Files(*.fit *.fits *.tif *.tiff *.png *.raw)"));
    if(!filePath.isEmpty())
    {
        flatPath = filePath;

        QFileInfo fi(filePath);
        ui->lineEdit_Flat->setText(fi.fileName());
    }
}

void FrameToolCal::on_pBtn_SelectBias_clicked()
{
    const QString dirPath = calibrationCaptureDir(QStringLiteral("Bias"));

    QString filePath;
    filePath = QFileDialog::getOpenFileName(this, tr("Open"), dirPath, tr("Image Files(*.fit *.fits *.tif *.tiff *.png *.raw)"));
    if(!filePath.isEmpty())
    {
        biasPath = filePath;

        QFileInfo fi(filePath);
        ui->lineEdit_Bias->setText(fi.fileName());
    }
}

void FrameToolCal::on_pBtn_EnableCal_clicked()
{
    if(ui->pBtn_EnableCal->text() == tr("Calibration ON"))
    {
        //16 位彩色（CV_16UC3）没有校正实现：applyFrameCalibration() 会直接返回 false，
        //这里先拦住并明确告知，避免"看起来打开了校正其实什么也没做"。
        if(ix.FrameB == 16 && ix.FrameC == 3)
        {
            QMessageBox::warning(this, tr("Warning"),
                                 tr("Frame calibration is not supported for 16-bit color images."),
                                 QMessageBox::Ok);

            ix.darkCal = false;
            ix.frameCal = false;
            updateMenuState();
            return;
        }

        if(ui->rBtn_DarkCal->isChecked())
        {
            if(darkPath == "") return;

            QString loadError;
            if(!loadCalibrationFrame(darkPath, ix.ImgData_Dark, loadError))
            {
                QMessageBox::critical(this, tr("Warning"), loadError, QMessageBox::Ok);
                ix.darkCal = false;
                ix.frameCal  = false;
                return;
            }
            ix.darkCal = true;
            ix.frameCal  = false;
        }
        else
        {
            if(darkPath == "" || flatPath == "" || biasPath == "") return;

            QString loadError;
            if(!loadCalibrationFrame(darkPath, ix.ImgData_Dark, loadError))
            {
                QMessageBox::critical(this, tr("Warning"), loadError, QMessageBox::Ok);
                return;
            }

            uint8_t *flatData = (uint8_t *)malloc(ix.FrameW*ix.FrameH*ix.FrameB*ix.FrameC/8);
            uint8_t *biasData = (uint8_t *)malloc(ix.FrameW*ix.FrameH*ix.FrameB*ix.FrameC/8);
            if(!loadCalibrationFrame(flatPath, flatData, loadError))
            {
                free(flatData);
                free(biasData);
                QMessageBox::critical(this, tr("Warning"), loadError, QMessageBox::Ok);
                return;
            }
            if(!loadCalibrationFrame(biasPath, biasData, loadError))
            {
                free(flatData);
                free(biasData);
                QMessageBox::critical(this, tr("Warning"), loadError, QMessageBox::Ok);
                return;
            }

//            double total1 = 0.0, total2 = 0.0, total3 = 0.0;
            ix.avgFlatBias1 = ix.avgFlatBias2 = ix.avgFlatBias3 = 0.0;
            if(ix.FrameB == 8 && ix.FrameC == 1)
            {
                for(int i = 0; i < ix.FrameW*ix.FrameH; i ++)
                {
                    ix.ImgData_FB[i] = flatData[i] - biasData[i];
                    if(ix.ImgData_FB[i] < 1) ix.ImgData_FB[i] = 1;
                    ix.avgFlatBias1 += ix.ImgData_FB[i];
                }
                ix.avgFlatBias1 /= static_cast<double>(ix.FrameW*ix.FrameH);
            }
            else if(ix.FrameB == 16 && ix.FrameC == 1)
            {
                for(int i = 0; i < ix.FrameW*ix.FrameH; i ++)
                {
                    ix.ImgData_FB[i] = (flatData[2*i+1]*256+flatData[2*i]) - (biasData[2*i+1]*256+biasData[2*i]);
                    if(ix.ImgData_FB[i] < 1) ix.ImgData_FB[i] = 1;
                    ix.avgFlatBias1 += ix.ImgData_FB[i];
                }
                ix.avgFlatBias1 /= static_cast<double>(ix.FrameW*ix.FrameH);
            }
            else if(ix.FrameB == 8 && ix.FrameC == 3)
            {
                for(int i = 0; i < ix.FrameW*ix.FrameH; i++)
                {
                    ix.ImgData_FB[3*i]   = flatData[3*i]   - biasData[3*i];
                    if(ix.ImgData_FB[3*i] < 1) ix.ImgData_FB[3*i] = 1;
                    ix.ImgData_FB[3*i+1] = flatData[3*i+1] - biasData[3*i+1];
                    if(ix.ImgData_FB[3*i+1] < 1) ix.ImgData_FB[3*i+1] = 1;
                    ix.ImgData_FB[3*i+2] = flatData[3*i+2] - biasData[3*i+2];
                    if(ix.ImgData_FB[3*i+2] < 1) ix.ImgData_FB[3*i+2] = 1;
                    ix.avgFlatBias1 += ix.ImgData_FB[3*i];
                    ix.avgFlatBias2 += ix.ImgData_FB[3*i+1];
                    ix.avgFlatBias3 += ix.ImgData_FB[3*i+2];
                }
                ix.avgFlatBias1 /= static_cast<double>(ix.FrameW*ix.FrameH);
                ix.avgFlatBias2 /= static_cast<double>(ix.FrameW*ix.FrameH);
                ix.avgFlatBias3 /= static_cast<double>(ix.FrameW*ix.FrameH);
            }

            ix.darkCal = false;
            ix.frameCal  = true;
            free(flatData);
            free(biasData);
        }
        ui->pBtn_EnableCal->setText(tr("Calibration OFF"));
        updateMenuState();
    }
    else
    {
        ix.darkCal = false;
        ix.frameCal  = false;
        ui->pBtn_EnableCal->setText(tr("Calibration ON"));
        updateMenuState();
    }
}
