#include "darkFrameTool.h"
#include "ui_darkFrameTool.h"
#include "calibrationAccumulator.h"
#include "highSpeedSaver.h"
#include "calibrationNaming.h"
#include "fitHeader.h"
#include "planner.h"
#include "ui_planner.h"
#include "managementMenu.h"
#include "ui_managementMenu.h"
#include "myStruct.h"
#include "include/dllqhyccd.h"
//#include "qhyccdStatus.h"

#include <QDebug>
#include <QTimer>
#include <QThread>
#include <QCoreApplication>
#include <QFileDialog>
#include <QMessageBox>
#include <QDebug>
#include <QMouseEvent>
#include <QSettings>
#include <QMutex>
#include <QDir>
#include <QDateTime>
#include <QUrl>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QItemDelegate>
#include <QSignalBlocker>
#include <QLayout>
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
#include <QRegularExpressionValidator>
#else
#include <QRegExpValidator>
#endif

DarkFrameTool *darkFrameTool_dialog;
extern bool darkframeflag;
extern qhyccd_handle *camhandle;

//曝光输入框的格式：最多 6 位小数，末尾多余的 0 去掉（与采集面板保持一致）
static QString formatExpValue(double value)
{
    QString text = QString::number(value, 'f', 6);
    while(text.endsWith(QLatin1Char('0')))
        text.chop(1);
    if(text.endsWith(QLatin1Char('.')))
        text.chop(1);
    if(text.isEmpty())
        text = QStringLiteral("0");
    return text;
}

//采集面板曝光单位下拉框：一个单位等于多少微秒（与 ix.ExpUnit 的取值相同）
static double expUnitOf(int comboIndex)
{
    switch(comboIndex)
    {
    case 0:  return 1.0;        //us
    case 1:  return 1000.0;     //ms
    case 2:  return 1000000.0;  //s
    case 3:  return 60000000.0; //min
    default: return 1000000.0;
    }
}

/*
 * 校正帧格式：comboBox_FrameFormat 的顺序与 plannerSaveFormat / savePlannerImage 的取值一致，
 * 都是 0 FIT / 1 TIF / 2 PNG / 3 RAW，因此下拉框索引可以直接当格式码使用。
 */
static int calibrationSaveFormat(int comboIndex)
{
    if(comboIndex < 0)  return 0;
    if(comboIndex > 3)  return 3;
    return comboIndex;
}

//HighSpeedSaver::writeImageFile() 用的格式标记（FIT 不走它，单独用 fitHeader 写）
static QString calibrationFormatToken(int format)
{
    switch(format)
    {
    case 0:  return QStringLiteral("FIT");
    case 2:  return QStringLiteral("PNG");
    case 3:  return QStringLiteral("RAW");
    case 1:
    default: return QStringLiteral("TIFF");
    }
}

static QString calibrationFileExt(int format)
{
    switch(format)
    {
    case 0:  return QStringLiteral(".fit");
    case 2:  return QStringLiteral(".png");
    case 3:  return QStringLiteral(".raw");
    case 1:
    default: return QStringLiteral(".tif");
    }
}

/*
 * 校正帧文件名由相机参数唯一决定，同一组参数再拍一次会得到同名文件。
 * 写盘前加 -2/-3... 序号，避免把上一次的母版覆盖掉。
 */
static QString uniqueCalibrationFileName(const QString &fileName)
{
    if(!QFile::exists(fileName))
        return fileName;

    const int dot = fileName.lastIndexOf('.');
    const QString base   = (dot > 0) ? fileName.left(dot) : fileName;
    const QString suffix = (dot > 0) ? fileName.mid(dot) : QString();

    for(int i = 2; i < 10000; i++)
    {
        const QString candidate = base + "-" + QString::number(i) + suffix;
        if(!QFile::exists(candidate))
            return candidate;
    }

    return fileName;
}

/*
 * 暗场工具只是“借用” planner 当执行引擎：备份用户原有的计划表与保存设置，
 * 采集结束后原样恢复，避免为了拍一张校正帧把用户的计划列表清掉。
 */
struct PlannerPlanRow
{
    Qt::CheckState check;
    QStringList    cells;      //列 1 .. columnCount-1 的文本
};

struct PlannerPlanSnapshot
{
    QVector<PlannerPlanRow> rows;
    QVariant folderPath;
    QString  folderText;
    QString  folderTip;
    QString  fileName;
    int      formatIndex;
};

static PlannerPlanSnapshot takePlannerSnapshot(Planner *planner)
{
    PlannerPlanSnapshot snap;
    snap.formatIndex = -1;

    if(planner == NULL)
        return snap;

    QTableWidget *table = planner->ui->tableWidget_planner;
    const int columnCount = table->columnCount();

    snap.rows.reserve(table->rowCount());
    for(int r = 0; r < table->rowCount(); r++)
    {
        PlannerPlanRow row;
        QTableWidgetItem *first = table->item(r, 0);
        row.check = first ? first->checkState() : Qt::Unchecked;

        for(int c = 1; c < columnCount; c++)
        {
            QTableWidgetItem *cell = table->item(r, c);
            row.cells << (cell ? cell->text() : QString());
        }

        snap.rows.append(row);
    }

    snap.folderPath  = planner->ui->pBtn_folder_planner->property("folderPath");
    snap.folderText  = planner->ui->pBtn_folder_planner->text();
    snap.folderTip   = planner->ui->pBtn_folder_planner->toolTip();
    snap.fileName    = planner->ui->textEdit_fileName->toPlainText();
    snap.formatIndex = planner->ui->comboBox_PlannerFormat->currentIndex();

    return snap;
}

static void restorePlannerSnapshot(Planner *planner, const PlannerPlanSnapshot &snap)
{
    if(planner == NULL)
        return;

    QTableWidget *table = planner->ui->tableWidget_planner;
    const int columnCount = table->columnCount();

    table->setRowCount(snap.rows.size());

    for(int r = 0; r < snap.rows.size(); r++)
    {
        const PlannerPlanRow &row = snap.rows.at(r);

        QTableWidgetItem *first = table->item(r, 0);
        if(first == NULL)
        {
            first = new QTableWidgetItem();
            first->setFlags(Qt::ItemIsEnabled|Qt::ItemIsSelectable|Qt::ItemIsDragEnabled);
            table->setItem(r, 0, first);
        }
        first->setCheckState(row.check);

        for(int c = 1; c < columnCount; c++)
        {
            QTableWidgetItem *cell = table->item(r, c);
            if(cell == NULL)
            {
                cell = new QTableWidgetItem();
                table->setItem(r, c, cell);
            }
            cell->setText((c - 1) < row.cells.size() ? row.cells.at(c - 1) : QString());
        }
    }

    planner->ui->pBtn_folder_planner->setProperty("folderPath", snap.folderPath);
    planner->ui->pBtn_folder_planner->setText(snap.folderText);
    planner->ui->pBtn_folder_planner->setToolTip(snap.folderTip);
    planner->ui->textEdit_fileName->setPlainText(snap.fileName);

    if(snap.formatIndex >= 0)
        planner->ui->comboBox_PlannerFormat->setCurrentIndex(snap.formatIndex);
}

//把采集面板滑条的范围/步长同步到本窗口的滑条
static void copySliderRange(QSlider *source, QSlider *target)
{
    const int step = qMax(1, source->singleStep());

    QSignalBlocker blocker(target);
    target->setRange(source->minimum(), source->maximum());
    target->setSingleStep(step);
    target->setPageStep(qMax(step, source->pageStep()));
}

//滑条与输入框双向联动：
//  拖动滑条              -> 输入框数值跟着变
//  输入数值              -> 滑条跟着动
//  超过最大值 / 结束输入  -> 输入框自动纠正为最大/最小值
static void bindSliderAndEdit(QSlider *slider, QLineEdit *edit, bool decimal)
{
    QObject::connect(slider, &QSlider::valueChanged, edit, [slider, edit, decimal](int){
        const QString text = decimal ? formatExpValue(slider->value())
                                     : QString::number(slider->value());
        if(edit->text().trimmed() != text)
            edit->setText(text);
    });

    QObject::connect(edit, &QLineEdit::textEdited, edit, [slider, edit, decimal](const QString &text){
        const QString trimmed = text.trimmed();
        if(trimmed.isEmpty())
            return;

        bool ok = false;
        const double value = trimmed.toDouble(&ok);
        if(!ok)
            return;

        if(value > slider->maximum())//超过最大值，输入框立即改成最大值
        {
            edit->setText(decimal ? formatExpValue(slider->maximum())
                                  : QString::number(slider->maximum()));

            QSignalBlocker blocker(slider);
            slider->setValue(slider->maximum());
            return;
        }

        QSignalBlocker blocker(slider);
        slider->setValue(qRound(value));
    });

    QObject::connect(edit, &QLineEdit::editingFinished, edit, [slider, edit, decimal](){
        const QString trimmed = edit->text().trimmed();

        bool ok = false;
        double value = trimmed.toDouble(&ok);

        if(!ok || trimmed.isEmpty())
            value = slider->value();//输入内容非法，恢复成滑条的当前值
        else if(value < slider->minimum())
            value = slider->minimum();
        else if(value > slider->maximum())
            value = slider->maximum();

        const QString text = decimal ? formatExpValue(value) : QString::number(qRound(value));
        if(edit->text() != text)
            edit->setText(text);

        QSignalBlocker blocker(slider);
        slider->setValue(qRound(value));
    });
}

//把一组「滑条 + 输入框」整体设成指定值
static void setIntValue(QSlider *slider, QLineEdit *edit, int value)
{
    value = qBound(slider->minimum(), value, slider->maximum());

    {
        QSignalBlocker blocker(slider);
        slider->setValue(value);
    }
    edit->setText(QString::number(value));
}

static void setExpValue(QSlider *slider, QLineEdit *edit, double value)
{
    value = qBound(static_cast<double>(slider->minimum()), value,
                   static_cast<double>(slider->maximum()));

    {
        QSignalBlocker blocker(slider);
        slider->setValue(qRound(value));
    }
    edit->setText(formatExpValue(value));
}

DarkFrameTool::DarkFrameTool(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::DarkFrameTool)
{
    ui->setupUi(this);

    //状态文本可能很长（例如 "Capturing calibration frames: 0 / 20"）：
    //让它不参与布局的宽度计算，否则点击 Start Capture 后窗口会被这段文字撑宽
    ui->label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    ui->label->setMinimumWidth(0);
    ui->label->setTextFormat(Qt::PlainText);

    //曝光输入框：允许小数，小数位数不限（格式校验与采集面板一致）
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    QRegularExpression rxExp("^\\d*\\.?\\d*$");
    ui->lineEdit_ExpTimesetting->setValidator(new QRegularExpressionValidator(rxExp, this));
#else
    QRegExp rxExp("^\\d*\\.?\\d*$");
    ui->lineEdit_ExpTimesetting->setValidator(new QRegExpValidator(rxExp, this));
#endif

    //三组控件：滑条与输入框双向联动，曝光允许小数
    bindSliderAndEdit(ui->horizontalSlider_Gainsetting,   ui->lineEdit_Gainsetting,   false);
    bindSliderAndEdit(ui->horizontalSlider_Offsetsetting, ui->lineEdit_Offsetsetting, false);
    bindSliderAndEdit(ui->horizontalSlider_ExpTimesetting,ui->lineEdit_ExpTimesetting,true);

    //曝光单位下拉框：切换单位时重设滑条范围并纠正越界数值
    QObject::connect(ui->comBox_ExpUnitsetting, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     this, &DarkFrameTool::onExpUnitChanged);
    applyExpUnit(ui->comBox_ExpUnitsetting->currentIndex());

    //初始值：显示本窗口时会被 syncValuesFromCaptureMenu() 覆盖成采集面板的数值
    setIntValue(ui->horizontalSlider_Gainsetting,   ui->lineEdit_Gainsetting,   0);
    setIntValue(ui->horizontalSlider_Offsetsetting, ui->lineEdit_Offsetsetting, 0);
    setExpValue(ui->horizontalSlider_ExpTimesetting,ui->lineEdit_ExpTimesetting,10);

    //连续模式校正帧拍摄：累加进度轮询
    m_capTimer = new QTimer(this);
    m_capTimer->setInterval(200);
    connect(m_capTimer, &QTimer::timeout, this, &DarkFrameTool::onCaptureTimer);

    m_capturing     = false;
    m_shutterClosed = false;
    m_liveUnitSaved = 0;
    m_liveSaved     = false;
    m_lastCollected = 0;
    m_savedGain     = 0;
    m_savedOffset   = 0;
    m_savedExpMs    = 0.0;

    //校正帧类型与保存目录的初始状态
    m_calType = 0;
    for(int i = 0; i < 3; i++)
        m_customDir[i].clear();
    updateSaveFolderButton();

    //窗口大小跟随布局（三组控件）自适应，并且保持固定尺寸
    // ui->gridLayout->setSizeConstraint(QLayout::SetFixedSize);
    this->setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);// hide the "?" help button ont the title bar
}

DarkFrameTool::~DarkFrameTool()
{
    delete ui;
}

/* 相机连接后：采集面板刚按相机能力设好范围，这里同步过来 */
void DarkFrameTool::camera_connected()
{
    syncRangesFromCaptureMenu();
}

/* 状态文本：按 label 当前宽度做右侧省略，完整内容放进 tooltip */
void DarkFrameTool::setStatusText(const QString &text)
{
    m_statusText = text;
    ui->label->setToolTip(text);

    const int avail = ui->label->width();
    if(avail <= 16 || text.isEmpty())
        ui->label->setText(text);
    else
        ui->label->setText(ui->label->fontMetrics().elidedText(text, Qt::ElideRight, avail));
}

/* 窗口尺寸变化后按新宽度重新省略，避免文本停留在旧宽度下的截断结果 */
void DarkFrameTool::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);

    if(!m_statusText.isEmpty())
        setStatusText(m_statusText);
}

/* 每次显示本窗口：范围、数值、曝光单位都对齐采集面板 */
void DarkFrameTool::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);

    syncRangesFromCaptureMenu();
    syncValuesFromCaptureMenu();

    //按当前选择的类型套用建议参数（Bias 的最短曝光等），并刷新目录按钮
    applyCalibrationDefaults(m_calType);
    updateSaveFolderButton();
}

void DarkFrameTool::onExpUnitChanged(int index)
{
    applyExpUnit(index);
}

/* 按曝光单位设置滑条范围（与采集面板一致），并把越界数值纠正到最大/最小值 */
void DarkFrameTool::applyExpUnit(int index)
{
    m_expUnit = expUnitOf(index);

    int minValue = 1;
    int maxValue = 1000;//us / ms

    if(m_expUnit == 1000000.0)//s
    {
        maxValue = 1200;
    }
    else if(m_expUnit == 60000000.0)//min
    {
        minValue = 20;
        maxValue = 180;
    }

    {
        QSignalBlocker blocker(ui->horizontalSlider_ExpTimesetting);
        ui->horizontalSlider_ExpTimesetting->setRange(minValue, maxValue);
    }

    //单位切换后数值可能落在新范围之外，统一纠正到最大/最小值
    bool ok = false;
    double value = ui->lineEdit_ExpTimesetting->text().trimmed().toDouble(&ok);
    if(!ok)
        value = ui->horizontalSlider_ExpTimesetting->value();

    setExpValue(ui->horizontalSlider_ExpTimesetting, ui->lineEdit_ExpTimesetting, value);
}

void DarkFrameTool::syncRangesFromCaptureMenu()
{
    if(!managerMenu)
        return;

    copySliderRange(managerMenu->ui->hSlider_Gain_capture,   ui->horizontalSlider_Gainsetting);
    copySliderRange(managerMenu->ui->hSlider_Offset_capture, ui->horizontalSlider_Offsetsetting);

    //曝光单位与对应面板保持一致：单帧取采集面板，连续模式取实时面板
    const int unitIndex = (ix.camStreamMode == 1)
            ? managerMenu->ui->comBoxLiveUnit->currentIndex()
            : managerMenu->ui->comBoxSingleUnit->currentIndex();
    {
        QSignalBlocker blocker(ui->comBox_ExpUnitsetting);
        ui->comBox_ExpUnitsetting->setCurrentIndex(unitIndex);
    }
    applyExpUnit(unitIndex);
}

/* 单帧模式取采集面板；连续模式取实时面板 / ix 中的当前值 */
int DarkFrameTool::sourceGain() const
{
    if(!managerMenu)
        return 0;

    if(ix.camStreamMode == 1)
        return managerMenu->ui->lineEditLiveGain->text().trimmed().toInt();

    return managerMenu->ui->hSlider_Gain_capture->value();
}

int DarkFrameTool::sourceOffset() const
{
    if(!managerMenu)
        return 0;

    if(ix.camStreamMode == 1)
        return managerMenu->ui->lineEditLiveOffset->text().trimmed().toInt();

    return managerMenu->ui->hSlider_Offset_capture->value();
}

/*
 * 亮场当前的曝光值，换算到本窗口使用的单位。
 * 面板单位存在 ix.ExpUnit（微秒/单位），本窗口单位是 m_expUnit，
 * 这样即使两边下拉框的项顺序或数量不同也不会算错。
 */
double DarkFrameTool::sourceExposureValue() const
{
    if(!managerMenu)
        return 0.0;

    bool ok = false;
    double value = 0.0;

    if(ix.camStreamMode == 1)
    {
        value = managerMenu->ui->lineEditLiveExp->text().trimmed().toDouble(&ok);
        if(!ok)
            value = managerMenu->ui->sliderLiveExposure->value();
    }
    else
    {
        value = managerMenu->ui->lineEdit_exposure_capture->text().trimmed().toDouble(&ok);
        if(!ok)
            value = managerMenu->ui->hSlider_exposure_capture->value();
    }

    const double sourceUnitUs = ix.ExpUnit;

    if(sourceUnitUs <= 0.0 || m_expUnit <= 0.0)
        return value;

    return value * sourceUnitUs / m_expUnit;
}

void DarkFrameTool::syncValuesFromCaptureMenu()
{
    if(!managerMenu)
        return;

    setIntValue(ui->horizontalSlider_Gainsetting,   ui->lineEdit_Gainsetting,   sourceGain());
    setIntValue(ui->horizontalSlider_Offsetsetting, ui->lineEdit_Offsetsetting, sourceOffset());

    const double expValue = sourceExposureValue();
    if(expValue > 0.0)
        setExpValue(ui->horizontalSlider_ExpTimesetting, ui->lineEdit_ExpTimesetting, expValue);
}

/* 当前类型对应的默认保存目录：Black / Flat / Bias */
QString DarkFrameTool::defaultSaveDir(int type) const
{
    QString sub = QStringLiteral("Black");
    if(type == 1)      sub = QStringLiteral("Flat");
    else if(type == 2) sub = QStringLiteral("Bias");

    return QCoreApplication::applicationDirPath() + "/" + sub;
}

/* 当前实际使用的保存目录：用户自定义优先，否则用默认 */
QString DarkFrameTool::currentSaveDir() const
{
    if(m_calType >= 0 && m_calType < 3 && !m_customDir[m_calType].isEmpty())
        return m_customDir[m_calType];

    return defaultSaveDir(m_calType);
}

void DarkFrameTool::updateSaveFolderButton()
{
    const QString dir = QDir::toNativeSeparators(currentSaveDir());
    ui->pushButton_FrameSaveFolder->setText(dir);
    ui->pushButton_FrameSaveFolder->setToolTip(dir);
}

/*
 * 按校正帧类型套用建议参数
 * 0 暗场：曝光与亮场一致，叠加 20 张
 * 1 平场：曝光先沿用亮场值（需按光源再调），叠加 20 张
 * 2 Bias：曝光取相机允许的最短值，叠加 100 张
 * 三类都要求 Gain / Offset 与亮场一致，取采集面板当前值
 */
void DarkFrameTool::applyCalibrationDefaults(int type)
{
    setIntValue(ui->horizontalSlider_Gainsetting,   ui->lineEdit_Gainsetting,   sourceGain());
    setIntValue(ui->horizontalSlider_Offsetsetting, ui->lineEdit_Offsetsetting, sourceOffset());

    if(type == 2)//Bias
    {
        ui->spinBox_RepeatCount->setValue(100);

        //取相机允许的最短曝光，并按大小选择合适的单位
        double minUs = ix.ExpTime_Min;
        if(minUs <= 0.0)
            minUs = 1.0;

        int    unitIndex = 0;//us
        double value     = minUs;
        if(minUs > 1000.0)
        {
            unitIndex = 1;//ms
            value = minUs / 1000.0;
            if(value > 1000.0)
            {
                unitIndex = 2;//s
                value = minUs / 1000000.0;
            }
        }

        ui->comBox_ExpUnitsetting->setCurrentIndex(unitIndex);//会触发 applyExpUnit
        setExpValue(ui->horizontalSlider_ExpTimesetting, ui->lineEdit_ExpTimesetting, value);
        return;
    }

    //暗场 / 平场
    ui->spinBox_RepeatCount->setValue(20);

    const double expValue = sourceExposureValue();
    if(expValue > 0.0)
        setExpValue(ui->horizontalSlider_ExpTimesetting, ui->lineEdit_ExpTimesetting, expValue);
}

void DarkFrameTool::on_radioButton_DarkFrame_toggled(bool checked)
{
    if(!checked)
        return;

    m_calType = 0;

    //先按当前面板同步曝光单位与量程，避免面板改过单位后本窗口仍用旧单位
    if(managerMenu)
    {
        syncRangesFromCaptureMenu();
        syncValuesFromCaptureMenu();
    }

    applyCalibrationDefaults(m_calType);
    updateSaveFolderButton();
}

void DarkFrameTool::on_radioButton_FlatFrame_toggled(bool checked)
{
    if(!checked)
        return;

    m_calType = 1;

    //先按当前面板同步曝光单位与量程，避免面板改过单位后本窗口仍用旧单位
    if(managerMenu)
    {
        syncRangesFromCaptureMenu();
        syncValuesFromCaptureMenu();
    }

    applyCalibrationDefaults(m_calType);
    updateSaveFolderButton();
}

void DarkFrameTool::on_radioButton_BiasFrame_toggled(bool checked)
{
    if(!checked)
        return;

    m_calType = 2;

    //先按当前面板同步曝光单位与量程，避免面板改过单位后本窗口仍用旧单位
    if(managerMenu)
    {
        syncRangesFromCaptureMenu();
        syncValuesFromCaptureMenu();
    }

    applyCalibrationDefaults(m_calType);
    updateSaveFolderButton();
}

/* 校正帧默认文件名：类型 + 时间戳，例如 Dark_20261119-132700 */
QString DarkFrameTool::defaultFrameBaseName() const
{
    QString type = QStringLiteral("Dark");
    if(m_calType == 1)      type = QStringLiteral("Flat");
    else if(m_calType == 2) type = QStringLiteral("Bias");

    return type + "_" + QDateTime::currentDateTime().toString("yyyyMMdd-hhmmss");
}

/* 选择保存目录：选择结果按类型分别记住 */
void DarkFrameTool::on_pushButton_FrameSaveFolder_clicked()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Select save folder"), currentSaveDir());
    if(dir.isEmpty())
        return;

    if(m_calType >= 0 && m_calType < 3)
        m_customDir[m_calType] = QDir::toNativeSeparators(dir);

    updateSaveFolderButton();
}

/* 打开当前校正帧的保存目录（不存在则先创建） */
void DarkFrameTool::on_pushButton_OpenSaveFolder_clicked()
{
    const QString dir = currentSaveDir();

    if(!QDir().mkpath(dir))
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"), tr("Cannot create the save folder."));
        return;
    }

    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

/* 连续模式：从实时流累加校正帧，凑够张数后写母版 */
/*
 * 连续模式：把本窗口的曝光/增益/偏置应用到实时面板（面板的槽会同步下发到相机），
 * 并记住面板原值，拍摄结束后恢复。
 */
void DarkFrameTool::saveLiveParameters()
{
    if(!managerMenu)
        return;

    m_liveUnitSaved   = managerMenu->ui->comBoxLiveUnit->currentIndex();
    m_liveExpSaved    = managerMenu->ui->lineEditLiveExp->text();
    m_liveGainSaved   = managerMenu->ui->lineEditLiveGain->text();
    m_liveOffsetSaved = managerMenu->ui->lineEditLiveOffset->text();
    m_liveSaved       = true;
}

void DarkFrameTool::restoreLiveParameters()
{
    if(!managerMenu || !m_liveSaved)
        return;

    managerMenu->ui->comBoxLiveUnit->setCurrentIndex(m_liveUnitSaved);
    if(!m_liveExpSaved.isEmpty())
        managerMenu->ui->lineEditLiveExp->setText(m_liveExpSaved);
    if(!m_liveGainSaved.isEmpty())
        managerMenu->ui->lineEditLiveGain->setText(m_liveGainSaved);
    if(!m_liveOffsetSaved.isEmpty())
        managerMenu->ui->lineEditLiveOffset->setText(m_liveOffsetSaved);

    m_liveSaved = false;
}

void DarkFrameTool::applyLiveParameters(int gain, int offset)
{
    if(!managerMenu)
        return;

    bool ok = false;
    const double expValue = ui->lineEdit_ExpTimesetting->text().trimmed().toDouble(&ok);
    if(!ok || expValue <= 0.0)
        return;

    saveLiveParameters();

    const double expUs = expValue * m_expUnit;

    qCritical() << "darkFrameTool(continuous): apply exp =" << expUs
                << "us, gain =" << gain << " offset =" << offset;

    //实时面板只有 us / ms / s 三种单位，按数值大小选一个能表示的
    int    unitIndex = 2;      //s
    double display   = expUs / 1000000.0;
    if(expUs < 1000.0)
    {
        unitIndex = 0;         //us
        display   = expUs;
    }
    else if(expUs < 1000000.0)
    {
        unitIndex = 1;         //ms
        display   = expUs / 1000.0;
    }

    managerMenu->ui->comBoxLiveUnit->setCurrentIndex(unitIndex);
    managerMenu->ui->lineEditLiveExp->setText(formatExpValue(display));
    managerMenu->ui->lineEditLiveGain->setText(QString::number(gain));
    managerMenu->ui->lineEditLiveOffset->setText(QString::number(offset));

    //等相机应用新的曝光参数，避免把旧曝光下的帧累加进来
    QCoreApplication::processEvents();
    QThread::msleep(300);
    QCoreApplication::processEvents();
}

void DarkFrameTool::startContinuousCapture(int gain, int offset, int repeat)
{
    if(!ix.isConnected)
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"), tr("Camera is not connected."));
        return;
    }

    if(HighSpeedSaver::instance()->isSaving())
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"),
                             tr("Frame Capture is running, please stop it first."));
        return;
    }

    //连续模式的图像来自实时流：必须把本窗口的曝光/增益/偏置应用到相机，
    //否则主文件是用实时面板的旧参数拍出来的，与本窗口显示和文件名都不符
    applyLiveParameters(gain, offset);

    QString error;
    if(!CalibrationAccumulator::instance()->start(static_cast<quint32>(repeat), error))
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"), error);
        return;
    }

    m_capturing     = true;
    m_lastCollected = 0;
    m_savedGain     = gain;
    m_savedOffset   = offset;
    m_shutterClosed = false;
    m_savedExpMs    = ui->lineEdit_ExpTimesetting->text().trimmed().toDouble() * m_expUnit / 1000.0;

    //暗场 / Bias 曝光期间关闭机械快门，平场必须保持打开
    if(ix.canMechanicalShutter && m_calType != 1)
    {
        ix.MechanicalShutterMode = 1;
        if(libqhyccd && camhandle)
            libqhyccd->ControlQHYCCDShutter(camhandle, 1);
        ix.LastMechanicalShutterMode = 1;
        m_shutterClosed = true;
    }

    ui->pBtn_startcapture->setEnabled(false);
    setStatusText(tr("Capturing calibration frames: %1 / %2").arg(0).arg(repeat));

    m_capWatch.start();
    m_capTimer->start();
}

/* 连续模式：轮询累加进度 */
void DarkFrameTool::onCaptureTimer()
{
    if(!m_capturing)
        return;

    const quint32 collected = CalibrationAccumulator::instance()->collected();
    const quint32 target    = CalibrationAccumulator::instance()->target();

    if(target > 0 && collected >= target)
    {
        finishContinuousCapture();
        return;
    }

    setStatusText(tr("Capturing calibration frames: %1 / %2").arg(collected).arg(target));

    if(collected != m_lastCollected)
    {
        m_lastCollected = collected;
        m_capWatch.restart();
    }
    else if(m_capWatch.elapsed() > 30000)
    {
        //30 秒没有新帧：多半是没在连续模式下启动预览/采集
        CalibrationAccumulator::instance()->abort();

        m_capturing = false;
        m_capTimer->stop();

        restoreLiveParameters();

        //恢复机械快门
        if(m_shutterClosed)
        {
            ix.MechanicalShutterMode = 0;
            if(libqhyccd && camhandle)
                libqhyccd->ControlQHYCCDShutter(camhandle, 0);
            ix.LastMechanicalShutterMode = 0;
            m_shutterClosed = false;
        }
        ui->pBtn_startcapture->setEnabled(true);
        setStatusText(tr("No frames received, please start live capture first."));
    }
}

/* 连续模式：取平均结果并按与单帧一致的规则写母版 */
void DarkFrameTool::finishContinuousCapture()
{
    m_capTimer->stop();
    m_capturing = false;

    restoreLiveParameters();

    //恢复机械快门
    if(m_shutterClosed)
    {
        ix.MechanicalShutterMode = 0;
        if(libqhyccd && camhandle)
            libqhyccd->ControlQHYCCDShutter(camhandle, 0);
        ix.LastMechanicalShutterMode = 0;
        m_shutterClosed = false;
    }

    quint32 width = 0, height = 0, bits = 0, channels = 0;
    unsigned char *data = CalibrationAccumulator::instance()->takeResult(width, height, bits, channels);

    CalibrationAccumulator::instance()->abort();
    ui->pBtn_startcapture->setEnabled(true);

    if(data == nullptr)
    {
        setStatusText(tr("No dark frame was written, please check the log."));
        return;
    }

    //保存格式：0 FIT / 1 TIF / 2 PNG / 3 RAW
    const int format = calibrationSaveFormat(ui->comboBox_FrameFormat->currentIndex());
    const QString ext = calibrationFileExt(format);

    const QString saveDir = currentSaveDir();
    QDir().mkpath(saveDir);

    const QString fileName = uniqueCalibrationFileName(calibrationImageFileName(
            saveDir, ext, ix.CamID,
            (int)ix.BinX, (int)ix.BinY,
            m_savedExpMs / 1000.0, m_savedGain, m_savedOffset,
            (int)bits, (int)channels,
            (int)width, (int)height,
            (int)ix.ReadMode, ix.Temp_Now));

    bool ok = false;
    QString error;

    if(format == 0)
    {
        //FIT 由 cfitsio 写，带完整头信息（相机/曝光/增益/温度等）
        fitHeader_dialog->FITwrite_Live(fileName, (int)width, (int)height,
                                        (int)bits, (int)channels, data);
        ok = QFile::exists(fileName);

        if(!ok)
            error = QStringLiteral("FIT write failed");
    }
    else
    {
        ok = HighSpeedSaver::writeImageFile(fileName, calibrationFormatToken(format), data,
                                            width, height, bits, channels, error);
    }

    if(ok)
        g_lastCalibrationSavedPath = fileName;
    CalibrationAccumulator::instance()->releaseResult(data);

    if(ok)
    {
        setStatusText(tr("Done."));
    }
    else
    {
        qWarning() << "write calibration frame failed:" << error;
        setStatusText(tr("No dark frame was written, please check the log."));
    }
}

void DarkFrameTool::Save2PLN(QString name,int rowcount,int value[],const QString &expText)
{
    //计划表列：0 Use | 1 BIN | 2 ExpTime(s) | 3 Repeat | 4 CFW | 5 Delay(s) |
    //          6 Gain | 7 Avg | 8 SubBlack | 9 SubBias | 10 Offset
    //暗场工具固定：Use=1、CFW=0、Avg=1、SubBlack=0、SubBias=0；BIN 沿用采集面板当前值，
    //避免计划把相机强行改成 1x1，导致校正帧与被校正的科学帧 BIN 不匹配。
    int curBin = 1;
    if(managerMenu != NULL)
    {
        if(ix.Bin88_Fun && managerMenu->ui->bin8x8->isChecked())      curBin = 8;
        else if(ix.Bin66_Fun && managerMenu->ui->bin6x6->isChecked()) curBin = 6;
        else if(ix.Bin44_Fun && managerMenu->ui->bin4x4->isChecked()) curBin = 4;
        else if(ix.Bin33_Fun && managerMenu->ui->bin3x3->isChecked()) curBin = 3;
        else if(ix.Bin22_Fun && managerMenu->ui->bin2x2->isChecked()) curBin = 2;
    }

    QFile file(name);

    if (file.open(QFile::WriteOnly | QFile::Truncate))
    {
        QDataStream data(&file);
        QString str;

        data.setVersion(QDataStream::Qt_4_8);
        // Write a header with a "magic number"
        data << quint32(0xA0B0C0D0);

        for( int r = 0; r < rowcount; ++r )
        {
            if(str.size() != 0)
                str += "\n";

            //always used in capture dark frame script
            str += "1";

            //BIN
            str += "," + QString::number(curBin);

            //ExpTime(s)：曝光列允许小数秒（1 µs = 0.000001 s）
            if(!expText.isEmpty())
                str += "," + expText;
            else
                str += "," + QString::number(value[6 * r + 0]);

            //Repeat
            str += "," + QString::number(value[6 * r + 1]);
            //CFW
            str += ",0";
            //Delay(s)
            str += "," + QString::number(value[6 * r + 2]);
            //Gain
            str += "," + QString::number(value[6 * r + 3]);
            //Avg = 1（校正帧必须多帧平均生成）
            str += ",1";
            //SubBlack / SubBias
            str += ",0,0";
            //Offset
            str += "," + QString::number(value[6 * r + 4]);
        }
        data << str;

        file.close();
    }
}

void DarkFrameTool::on_pBtn_startcapture_clicked()
{
    //界面参数：Gain / Offset / ExpTime / 叠加张数 / 保存格式 / 类型 / 保存目录
    bool okGain = false, okOffset = false, okExp = false;

    const int gain = ui->lineEdit_Gainsetting->text().trimmed().toInt(&okGain);
    const int offset = ui->lineEdit_Offsetsetting->text().trimmed().toInt(&okOffset);
    const double expValue = ui->lineEdit_ExpTimesetting->text().trimmed().toDouble(&okExp);
    const int repeat = ui->spinBox_RepeatCount->value();

    if(!okGain || !okOffset || !okExp || expValue <= 0.0)
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"),
                             tr("Gain, Offset and ExpTime must be valid numbers, and ExpTime must be greater than 0."));
        return;
    }

    if(repeat < 1)
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"), tr("Frame count must be greater than 0."));
        return;
    }

    //连续模式：不经过 planner，直接从实时流累加校正帧
    if(ix.camStreamMode == 1)
    {
        startContinuousCapture(gain, offset, repeat);
        return;
    }

    //保存格式：0 FIT / 1 TIF / 2 PNG / 3 RAW
    const int format = calibrationSaveFormat(ui->comboBox_FrameFormat->currentIndex());

    //保存目录：默认按类型取 Black / Flat / Bias，用户自定义优先
    const QString saveDir = currentSaveDir();
    if(!QDir().mkpath(saveDir))
    {
        QMessageBox::warning(this, tr("Capture Dark Frame Tool"), tr("Cannot create the save folder."));
        return;
    }

    //输入框里的曝光值使用本窗口当前的单位，plan 文件里统一按秒保存
    const double expSeconds = expValue * m_expUnit / 1000000.0;

    qCritical() << "darkFrameTool: type =" << m_calType
             << " raw =" << expValue << " unit(us) =" << m_expUnit
             << " => exp =" << expSeconds << "s";

    const int col = 6;
    int value[col];

    memset(value, 0, sizeof(value));

    value[0] = qRound(expSeconds);   //ExpTime(s)，小数由 expText 传给 Save2PLN
    value[1] = repeat;               //Repeat：叠加张数，最后平均成一张校正帧
    value[2] = 0;                    //Delay(s)
    value[3] = gain;                 //Gain，百分比
    value[4] = offset;               //Offset

    //采集期间给界面反馈，并禁止重复点击
    ui->pBtn_startcapture->setEnabled(false);
    if(m_calType == 1)
        setStatusText(tr("Capturing flat frames, please wait..."));
    else
        setStatusText(tr("Capturing dark frames, please cover the telescope..."));
    QApplication::processEvents();

    //机械快门：暗场 / Bias 曝光期间关闭，平场必须保持打开
    const bool useShutter = ix.canMechanicalShutter && (m_calType != 1);
    if(useShutter)
    {
        ix.MechanicalShutterMode = 1;
    }
    else if(ix.canMechanicalShutter)
    {
        ix.MechanicalShutterMode = 0;
        if(libqhyccd && camhandle)
            libqhyccd->ControlQHYCCDShutter(camhandle, 0);
        ix.LastMechanicalShutterMode = 0;
    }

    //先备份 planner 里用户原有的计划表、保存目录与文件名，采集结束后恢复
    const PlannerPlanSnapshot savedPlannerState = takePlannerSnapshot(planner_dialog);

    //把保存目录与默认文件名同步到 planner 窗口
    const QString folderText = QDir::toNativeSeparators(saveDir);
    planner_dialog->ui->pBtn_folder_planner->setProperty("folderPath", saveDir);
    planner_dialog->ui->pBtn_folder_planner->setText(folderText);
    planner_dialog->ui->pBtn_folder_planner->setToolTip(folderText);
    planner_dialog->ui->textEdit_fileName->setPlainText(defaultFrameBaseName());

    //让 planner 这一次按“多帧平均 + 指定格式 + 指定目录”采集
    planner_dialog->forceAverageForDark = true;
    planner_dialog->forcedSaveFormat = format;
    planner_dialog->calSaveDir = saveDir;

    //planner 窗口里的格式下拉框同步成暗场工具选择的格式，用户能直接看到本次会存成什么格式
    planner_dialog->ui->comboBox_PlannerFormat->setCurrentIndex(format);

    //校正帧必须落盘：临时取消 planner 的 “Disable Auto Save”，采集结束后恢复用户原来的勾选
    const bool savedDisableAutoSave = planner_dialog->ui->checkBox_disableAutoSave->isChecked();
    planner_dialog->ui->checkBox_disableAutoSave->setChecked(false);

    //用固定小数格式，避免 1 µs 被写成 "1e-06" 这种科学计数法
    Save2PLN(QString("darkframetool.PLN"), 1, value, formatExpValue(expSeconds));

    planner_dialog->show();
    planner_dialog->loadPLN("./darkframetool.PLN");

    //计划表行数 = 本次要拍的条目数；为 0 说明 PLN 没被解析出来，plan 会立刻结束（不写任何文件）
    qCritical() << "darkFrameTool: plan rows ="
                << planner_dialog->ui->tableWidget_planner->rowCount()
                << "format" << format << "dir" << saveDir;

    //记下采集面板原来的曝光设置：计划执行期间引擎会改写它（Bias 会改成最短曝光），
    //执行完必须恢复，否则下一次拍暗场/平场会沿用 Bias 的曝光
    const QString savedExpText = managerMenu->ui->lineEdit_exposure_capture->text();
    const int     savedUnit    = managerMenu->ui->comBoxSingleUnit->currentIndex();

    g_lastCalibrationSavedPath.clear();
    darkframeflag = true;

    planner_dialog->on_pBtn_start_planner_clicked();//阻塞，直到计划执行完

    //恢复采集面板原来的曝光设置
    managerMenu->ui->comBoxSingleUnit->setCurrentIndex(savedUnit);
    managerMenu->ui->lineEdit_exposure_capture->setText(savedExpText);

    planner_dialog->forceAverageForDark = false;
    planner_dialog->forcedSaveFormat = -1;
    planner_dialog->calSaveDir.clear();

    //恢复用户原来的 “Disable Auto Save” 勾选
    planner_dialog->ui->checkBox_disableAutoSave->setChecked(savedDisableAutoSave);

    //把 planner 的计划表、保存目录、文件名、格式恢复成用户原来的样子
    restorePlannerSnapshot(planner_dialog, savedPlannerState);

    //校正图像拍摄完成后关闭 planner 窗口
    planner_dialog->close();

    if(useShutter)
    {
        ix.MechanicalShutterMode = 0;
        if(libqhyccd && camhandle)
            libqhyccd->ControlQHYCCDShutter(camhandle, 0);
        ix.LastMechanicalShutterMode = 0;
    }

    //结果反馈：按引擎的命名规则拼出校正帧路径并检查是否真的写出来了
    const QString outPath = g_lastCalibrationSavedPath;

    if(!outPath.isEmpty() && QFile::exists(outPath))
        setStatusText(tr("Done."));
    else
        setStatusText(tr("No dark frame was written, please check the log."));

    ui->pBtn_startcapture->setEnabled(true);
}
