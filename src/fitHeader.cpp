#include "fitHeader.h"
#include "ui_fitHeader.h"
#include "ezCap.h"
#include "mainMenu.h"
#include "fitsio.h"
#include "outputdebug.h"

#include <QFile>
#include <QtCore/QTextStream>
#include <QCloseEvent>
#include <QLabel>
#include <QDebug>
#include <QAbstractButton>
#include <QStylePainter>
#include <QDir>
#include <QListView>
#include <QDateTime>

#if (QT_VERSION < QT_VERSION_CHECK(6, 0, 0))
#include <QTextCodec>
#endif

FitHeader *fitHeader_dialog;
extern IX ix;

FitHeader::FitHeader(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::FitHeader)
{
    ui->setupUi(this);

    setFixedSize(this->width(), this->height());//设置窗口不可改变大小
    this->setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);// hide the "?" help button ont the title bar

    ui->keyName_fitHeader->setView(new QListView());  //结合style.qss设置combobox中item高度

    //行和列的大小设为与内容相匹配
    ui->tableWidget_fitHeader->resizeColumnsToContents();
    ui->tableWidget_fitHeader->resizeRowsToContents();
    ui->tableWidget_fitHeader->horizontalHeader()->setFixedHeight(22);//表头高度固定
    //ui->tableWidget_fitHeader->horizontalHeader()->setClickable(false);//列表头不可点击
    ui->tableWidget_fitHeader->setColumnWidth(0,80);
    ui->tableWidget_fitHeader->setColumnWidth(1,80);
    ui->tableWidget_fitHeader->horizontalHeader()->setVisible(true);//表头可见
    ui->tableWidget_fitHeader->verticalHeader()->setVisible(true);
    ui->tableWidget_fitHeader->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed); //行表头宽高固定
    ui->tableWidget_fitHeader->verticalHeader()->setDefaultAlignment(Qt::AlignCenter | Qt::AlignVCenter); //行表头文字居中

    //设置tableWidget左上角CornerButton text
    //Qt中API没有提供直接的访问方式,可以通过findChild()来定位到该按钮,然后设置其文本及显示宽度.
    QAbstractButton *btn = ui->tableWidget_fitHeader->findChild<QAbstractButton*>();
    if (btn)
    {
        btn->setText(tr("Keyword"));
        btn->setStyleSheet("color:white;font:12px Tahoma;");//设置text颜色，字体，大小（位置设置似乎无效）

        btn->installEventFilter(this);//添加事件过滤注册，用于实现设置cornerButton的text,color,positon等

        // adjust the width of the vertical header to match the preferred corner button width
        // (unfortunately QAbstractButton doesn't implement any size hinting functionality)
        QStyleOptionHeader opt;
        opt.text = btn->text();
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
        QSize s = (btn->style()->sizeFromContents(QStyle::CT_HeaderSection, &opt, QSize(), btn).expandedTo(QSize(60, 20)));
#else
        QSize s = (btn->style()->sizeFromContents(QStyle::CT_HeaderSection, &opt, QSize(), btn).expandedTo(QApplication::globalStrut()));
#endif
        if (s.isValid())
           ui->tableWidget_fitHeader->verticalHeader()->setMinimumWidth(s.width());
    }

    ui->keyName_fitHeader->installEventFilter(this);//在keyname_fitHeader控件上安装过滤器

    //关联表格中 当前选择行改变的信号与响应槽函数
    connect(ui->tableWidget_fitHeader->selectionModel(), SIGNAL(selectionChanged(QItemSelection,QItemSelection)),
            this, SLOT(selectedRowChanged(QItemSelection,QItemSelection)));


}

FitHeader::~FitHeader()
{
    delete ui;
}

/**
 * @brief FitHeader::selectedRowChanged   当前选中行改变
 * @param selected
 * @param deselected
 */
void FitHeader::selectedRowChanged(const QItemSelection &selected, const QItemSelection &deselected)
{
    //selected.indexes().size()获取选择的行总数
    //获取当前选中的行所在行号，由于tableWidget只允许单选，故selected中只有一个值
    int curRow = selected.at(0).topLeft().row();

    //set currentIndex of keyname comboBox
    ui->keyName_fitHeader->setCurrentIndex(curRow);

}

/**
 * @brief FitHeader::on_keyName_fitHeader_currentIndexChanged   改变keyname comboBoxd当前选择项
 * @param index
 */
void FitHeader::on_keyName_fitHeader_currentIndexChanged(int index)
{
    //set the row of this index selected in table
    //ui->tableWidget_fitHeader->selectRow(index);

    if(ui->tableWidget_fitHeader->item(index, 0) == 0)
    {
        // the item for the given row and column has not been set, item(index, 0) return 0
        ui->value_fitHeader->setText("");
    }
    else
    {
        //set the value of value_fitHeader editText control
        ui->value_fitHeader->setText(ui->tableWidget_fitHeader->item(index,0)->text());
    }

    //set status of radioButtons
    if(ui->tableWidget_fitHeader->item(index,1)->text() == "TINT")
    {
        ui->rBtn_integer_fitHeader->setChecked(true);
    }
    else if(ui->tableWidget_fitHeader->item(index,1)->text() == "TDOUBLE")
    {
        ui->rBtn_double_fitHeader->setChecked(true);
    }
    else if(ui->tableWidget_fitHeader->item(index,1)->text() == "TLOGICAL")
    {
        ui->rBtn_logical_fitHeader->setChecked(true);
    }
    else
    {
        ui->rBtn_string_fitHeader->setChecked(true);
    }

    ui->rBtn_integer_fitHeader->setEnabled(false);
    ui->rBtn_double_fitHeader->setEnabled(false);
    ui->rBtn_logical_fitHeader->setEnabled(false);
    ui->rBtn_string_fitHeader->setEnabled(false);

    QString curKey = ui->tableWidget_fitHeader->verticalHeaderItem(index)->text();
    if(curKey.compare("SIMPLE") == 0 || curKey.compare("BITPIX") == 0 ||
       curKey.compare("NAXIS") == 0 || curKey.compare("NAXIS1") == 0 ||
       curKey.compare("NAXIS2") == 0 || curKey.compare("SWCREATE") == 0 ||
       curKey.compare("INSTRUME") == 0 )
    {
        ui->value_fitHeader->setEnabled(false);
        ui->pBtn_set_fitHeader->setEnabled(false);
        ui->pBtn_delete_fitHeader->setEnabled(false);
    }
    else
    {
        ui->value_fitHeader->setEnabled(true);
        ui->pBtn_set_fitHeader->setEnabled(true);
        ui->pBtn_delete_fitHeader->setEnabled(true);
    }
}

/**
 * @brief FitHeader::on_pBtn_set_fitHeader_clicked  点击set按钮
 */
void FitHeader::on_pBtn_set_fitHeader_clicked()
{
    QString keyname = ui->keyName_fitHeader->currentText();
    QString value = ui->value_fitHeader->toPlainText();
    QString dataType;

    if(ui->rBtn_integer_fitHeader->isChecked())
        dataType = "TINT";
    else if(ui->rBtn_double_fitHeader->isChecked())
        dataType = "TDOUBLE";
    else if(ui->rBtn_logical_fitHeader->isChecked())
        dataType = "TLOGICAL";
    else
        dataType = "TSTRING";

    //if set Button text is 'set', update current row data; then if 'add', add a new row
    if(ix.fitHeadEditState == FitHeader_Set)//ui->pBtn_set_fitHeader->text() == "Set")
    {
        int rowNum = ui->tableWidget_fitHeader->currentRow();
        ui->tableWidget_fitHeader->setItem(rowNum,0,new QTableWidgetItem(value));
    }
    else if(ix.fitHeadEditState == FitHeader_Add)//ui->pBtn_set_fitHeader->text() == "Add")
    {
        int rowCount = ui->tableWidget_fitHeader->rowCount();
        //insert a new row
        ui->tableWidget_fitHeader->insertRow(rowCount);
        //设置新加行的行高
        ui->tableWidget_fitHeader->setRowHeight(rowCount,22);
        //set item
        ui->tableWidget_fitHeader->setItem(rowCount,0,new QTableWidgetItem(value));
        ui->tableWidget_fitHeader->setItem(rowCount,1,new QTableWidgetItem(dataType));
        ui->tableWidget_fitHeader->setVerticalHeaderItem(rowCount, new QTableWidgetItem(keyname));

        //新增行之后，keyname comboBox也要相应增加item
        ui->keyName_fitHeader->addItem(keyname);
        //设置新增行为当前选择行
        ui->tableWidget_fitHeader->selectRow(rowCount);
    }

    //Add or Set done, then reset edit status to FitHeader_Set
    ui->rBtn_integer_fitHeader->setEnabled(false);
    ui->rBtn_double_fitHeader->setEnabled(false);
    ui->rBtn_logical_fitHeader->setEnabled(false);
    ui->rBtn_string_fitHeader->setEnabled(false);
    ui->pBtn_delete_fitHeader->setEnabled(true);
    ui->pBtn_set_fitHeader->setEnabled(true);
    ui->pBtn_set_fitHeader->setText(tr("Set"));
    ix.fitHeadEditState = FitHeader_Set;//set state
}

/**
 * @brief FitHeader::on_pBtn_delete_fitHeader_clicked
 */
void FitHeader::on_pBtn_delete_fitHeader_clicked()
{
    int curRow = ui->tableWidget_fitHeader->currentRow();
    ui->tableWidget_fitHeader->removeRow(curRow);

    //删除行后，keyname comboBox也要对应删除
    ui->keyName_fitHeader->removeItem(curRow);
}

/**
 * @brief FitHeader::eventFilter  事件过滤机制
 * @param o
 * @param e
 * @return
 */
bool FitHeader::eventFilter(QObject* o, QEvent* e)
{
    if (e->type() == QEvent::Paint)
    {
        QAbstractButton* btn = qobject_cast<QAbstractButton*>(o);
        if (btn)
        {
            // paint by hand (borrowed from QTableCornerButton)
            QStyleOptionHeader opt;
            opt.initFrom(btn);
            QStyle::State state = QStyle::State_None;
            if (btn->isEnabled())
                state |= QStyle::State_Enabled;
            if (btn->isActiveWindow())
                state |= QStyle::State_Active;
            if (btn->isDown())
                state |= QStyle::State_Sunken;
            opt.state = state;
            opt.textAlignment = Qt::AlignCenter;//设置cornerbutton text位置居中
            opt.rect = btn->rect();
            opt.text = btn->text(); // this line is the only difference to QTableCornerButton

            opt.position = QStyleOptionHeader::OnlyOneSection;
            QStylePainter painter(btn);
            painter.drawControl(QStyle::CE_Header, opt);
            return true; // eat event

        }
    }

    if(o == ui->keyName_fitHeader)
    {
        //处理keyname_fitHeader控件 失去焦点事件
        if(e->type() == QEvent::FocusOut)
        {
            bool isNewKey = false;
            for(int i=0; i<ui->tableWidget_fitHeader->rowCount(); i++)
            {
                if(ui->keyName_fitHeader->currentText() == ui->tableWidget_fitHeader->verticalHeaderItem(i)->data(Qt::DisplayRole).toString())
                {
                    isNewKey = false;
                    break;
                }
                else
                {
                    isNewKey = true;
                    continue;
                }
            }

            if(isNewKey)
            {   //new key
                ui->value_fitHeader->setText("");
                ui->rBtn_integer_fitHeader->setEnabled(true);
                ui->rBtn_double_fitHeader->setEnabled(true);
                ui->rBtn_logical_fitHeader->setEnabled(true);
                ui->rBtn_string_fitHeader->setEnabled(true);
                ui->rBtn_string_fitHeader->setChecked(true);
                ui->pBtn_delete_fitHeader->setEnabled(false);
                ui->pBtn_set_fitHeader->setEnabled(true);
                ui->pBtn_set_fitHeader->setText(tr("Add"));
                ix.fitHeadEditState = FitHeader_Add;//add state
            }
        }
    }

    return false;
}

/**
 * @brief FitHeader::saveAsCSV   保存fitHeader table为csv文件
 * @param name
 */
void FitHeader::saveAsCSV(QString name)
{
    QFile file(name);    

    if (file.open(QFile::WriteOnly | QFile::Truncate))
    {
        QTextStream data( &file );
        QStringList strList;
        QString iKey;
        QString iText;

        //point the 0row 0column is " " in csv file
        strList << " ";
        // add horizontal header to csv file
        for( int c = 0; c < ui->tableWidget_fitHeader->columnCount(); ++c)
        {
            strList << ui->tableWidget_fitHeader->horizontalHeaderItem(c)->data(Qt::DisplayRole).toString();
        }
        data << strList.join(",") << "\n";

        for( int r = 0; r < ui->tableWidget_fitHeader->rowCount(); ++r)
        {
            strList.clear();
            //add the vertical header to csv file
            iKey = ui->tableWidget_fitHeader->verticalHeaderItem(r)->data(Qt::DisplayRole).toString();
            strList << iKey;
            //add the table item to csv file
            for( int c = 0; c < ui->tableWidget_fitHeader->columnCount(); ++c )
            {
                if(c == 0)
                {
                    if(iKey.compare("SIMPLE") == 0 || iKey.compare("NAXIS") == 0 || iKey.compare("BSCALE") == 0 ||
                       iKey.compare("BZERO") == 0 || iKey.compare("OBJECT") == 0 || iKey.compare("TELESCOP") == 0 ||
                       iKey.compare("OBSERVER") == 0 || iKey.compare("SWCREATE") == 0 || iKey.compare("INSTRUME") == 0)
                    {
                        if(ui->tableWidget_fitHeader->item(r,c) == 0)
                            iText = "";
                        else
                            iText = ui->tableWidget_fitHeader->item(r,c)->text();
                    }
                    else
                    {
                        iText = "";
                    }
                }
                else
                {
                    if(ui->tableWidget_fitHeader->item(r,c) == 0)
                    {
                        if(c == 1)
                            iText = "TSTRING";
                        else
                            iText = "";
                    }
                    else
                    {
                        iText = ui->tableWidget_fitHeader->item(r,c)->text();
                    }
                }

                strList << iText;
            }
            data << strList.join( "," )+"\n";
        }
        file.close();
    }

    qDebug() << "CSV file saved";
}

/**
 * 加载csv文件
 * @brief FitHeader::loadCSV
 * @param fileName
 */
void FitHeader::loadCSV(QString fileName)
{
    QString data;
    QStringList rowOfData;
    QStringList rowData;

    QFile fileCSV(fileName);
    if(fileCSV.exists())
    {
        data.clear();
        rowOfData.clear();
        rowData.clear();

        if (fileCSV.open(QFile::ReadOnly))
        {
            data = fileCSV.readAll();
            //Value on each row
            rowOfData = data.split("\n");
            fileCSV.close();
        }

        //由于保存csv文件时+“\n“标记，故data.split("\n")会多一行空数据,number of row为rowOfData.size()-1.
        //x=0是表horizontalHeader数据，循环开始x=1.
        for (int x = 1; x < rowOfData.size()-1; x++)
        {
            //data of column
            rowData = rowOfData.at(x).split(",");

            //qDebug() << rowData.at(0) << rowData.at(1) << rowData.at(2) << rowData.at(3);
            keyWords.append(rowData.at(0));
            values.append(rowData.at(1));
            dataTypes.append(rowData.at(2));
            descriptions.append(rowData.at(3));

        }
        qDebug() << "CSV file loaded";
    }
    else
    {
        for(int i=0; i<ui->tableWidget_fitHeader->rowCount(); i++)
        {
            keyWords.append(ui->tableWidget_fitHeader->verticalHeaderItem(i)->text());
            if(ui->tableWidget_fitHeader->item(i, 0) == 0)
                values.append("");
            else
                values.append(ui->tableWidget_fitHeader->item(i, 0)->text());
            if(ui->tableWidget_fitHeader->item(i, 1) == 0)
                dataTypes.append("TSTRING");
            else
                dataTypes.append(ui->tableWidget_fitHeader->item(i, 1)->text());
            if(ui->tableWidget_fitHeader->item(i, 2) == 0)
                descriptions.append("");
            else
                descriptions.append(ui->tableWidget_fitHeader->item(i, 2)->text());

        }
        qDebug() << "No CSV file found!";
    }

    this->initFitHeader();
    //ui->gBox_key_fitHeader->setEnabled(true);
}

void FitHeader::initFitHeader()
{
    //clear all rows...
    int rowN = ui->tableWidget_fitHeader->rowCount();
    while(rowN >= 0)
    {
        ui->tableWidget_fitHeader->removeRow(rowN);
        rowN--;
    }

    //add new rows
    ui->tableWidget_fitHeader->setRowCount(keyWords.size());
    for(int i=0; i<ui->tableWidget_fitHeader->rowCount(); i++)
    {
        ui->tableWidget_fitHeader->setRowHeight(i,22);
        //set item
        ui->tableWidget_fitHeader->setVerticalHeaderItem(i, new QTableWidgetItem(keyWords.at(i)));
        ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(values.at(i)));
        ui->tableWidget_fitHeader->setItem(i, 1, new QTableWidgetItem(dataTypes.at(i)));
        ui->tableWidget_fitHeader->setItem(i, 2, new QTableWidgetItem(descriptions.at(i)));
    }

    //加载行表头数据到keyname comboBox中
    ui->keyName_fitHeader->addItems(keyWords);
}

void FitHeader::FITRead(QString nameStr,long length,unsigned char *Buf)
{
    fitsfile *fptr;
    int status;
    std::string str = nameStr.toStdString();
    const char* ch = str.c_str();
    long firstelem = 1;
    long nelem = length;

    fits_open_image(&fptr,ch,READONLY,&status);

    fits_read_img(fptr,TUSHORT,firstelem,nelem,NULL,Buf,NULL,&status);

    fits_close_file(fptr,&status);
}

int FitHeader::FITRead_Common(QString filename, uint32_t *ImgW, uint32_t *ImgH, uint32_t *ImgB, uint32_t *ImgC, uint8_t *ImgData)
{
    fitsfile *fptr;
    int status = 0, imgtype, naxis, maxdim = 3;
    long naxes[3] = { 0 };
    long fpixel = 1;

    /* Open the fits file */
    fits_open_file(&fptr, filename.toStdString().c_str(), READONLY, &status);

    /* Get image params (size dimension color/mono) */
    fits_get_img_param(fptr, maxdim, &imgtype, &naxis, naxes, &status);
    OutputDebug("QHYCCDEZCAP | %s | %s | imgtype = %d naxis = %d naxes = %d %d %d", __FILE__, __FUNCTION__, imgtype, naxis, naxes[0], naxes[1], naxes[2]);

    *ImgW = static_cast<uint32_t>(naxes[0]);
    *ImgH = static_cast<uint32_t>(naxes[1]);
    *ImgB = static_cast<uint32_t>(imgtype);
    *ImgC = (naxis==2) ? 1 : 3;

    if(*ImgW!=ix.FrameW || *ImgH!=ix.FrameH || *ImgB!=ix.FrameB || *ImgC!=ix.FrameC)
    {
        return 1;
    }

    int datatype = 0;
    int bitpix = 0;
    long nelements = 0;
    if(*ImgB == 8 && *ImgC == 1)
    {
        bitpix    = BYTE_IMG;
        naxis     = 2;
        nelements = naxes[0] * naxes[1];
        datatype  = TBYTE;
    }
    else if(*ImgB == 16 && *ImgC == 1)
    {
        bitpix    = USHORT_IMG;
        naxis     = 2;
        nelements = naxes[0] * naxes[1];
        datatype  = TUSHORT;
    }
    else if(*ImgB == 8 && *ImgC == 3)
    {
        bitpix    = BYTE_IMG;
        naxis     = 3;
        nelements = naxes[0] * naxes[1] * naxes[2];
        datatype  = TBYTE;
    }
    else if(*ImgB == 16 && *ImgC == 3)
    {
        bitpix    = USHORT_IMG;
        naxis     = 6;
        nelements = naxes[0] * naxes[1] * naxes[2];
        datatype  = TUSHORT;
    }else{}

    uint8_t *buffer = static_cast<uint8_t *>(malloc(*ImgW * *ImgH * *ImgB * *ImgC / 8));
    fits_read_img(fptr, datatype, fpixel, nelements, nullptr, buffer, nullptr, &status);
    if(*ImgC == 3)
    {
        for(int j = 0; j < *ImgW * *ImgH; j++)
        {
            if(*ImgB == 8)
            {
                ImgData[3*j]   = buffer[j + *ImgW * *ImgH * 2];
                ImgData[3*j+1] = buffer[j + *ImgW * *ImgH];
                ImgData[3*j+2] = buffer[j];
            }
            else
            {
                ImgData[6*j]   = buffer[2*j   + *ImgW * *ImgH * 4];
                ImgData[6*j+1] = buffer[2*j+1 + *ImgW * *ImgH * 4];
                ImgData[6*j+2] = buffer[2*j   + *ImgW * *ImgH * 2];
                ImgData[6*j+3] = buffer[2*j+1 + *ImgW * *ImgH * 2];
                ImgData[6*j+4] = buffer[2*j];
                ImgData[6*j+5] = buffer[2*j+1];
            }
        }
    }
    else
    {
        memcpy(ImgData, buffer, *ImgW * *ImgH * *ImgC * (*ImgB / 8));
    }

    free(buffer);

    fits_close_file(fptr, &status);

    return 0;
}


static void copyFitField(char *dst, int dstSize, const QByteArray &src)
{
    if(dstSize <= 0)
        return;
    int n = src.size();
    if(n < 0)
        n = 0;
    if(n >= dstSize)
        n = dstSize - 1;
    if(n > 0)
        memcpy(dst, src.constData(), (size_t)n);
    dst[n] = '\0';
}

static QByteArray encodeFitsPath(const QString &filename)
{
    const QString path = QDir::toNativeSeparators(filename);
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
    QByteArray encoded = QStringEncoder("GB18030")(path);
#else
    QTextCodec *codec = QTextCodec::codecForName("GB18030");
    QByteArray encoded = codec ? codec->fromUnicode(path) : QByteArray();
#endif
    if(encoded.isEmpty())
        encoded = path.toLocal8Bit();
    return encoded;
}

// fits_create_file() parses CFITSIO extended-filename syntax. Parentheses,
// brackets and some other characters that are legal in a Windows path make
// that parse fail, so create the file by its literal path instead.
static int createFitsOnDisk(fitsfile **fptr, const QString &filename)
{
    int status = 0;
    const QByteArray encoded = encodeFitsPath(filename);
    fits_create_diskfile(fptr, encoded.constData(), &status);
    return status;
}

/**
 * @brief FitHeader::FITWrite  根据设置的FitHeader写FIT文件
 * @param nameStr  文件名（包含后缀）
 * @param Buf
 */
bool FitHeader::FITWrite(QString nameStr, unsigned char *Buf)
{
    //文件保存
    //流程为：首先将检测是否有重名文件，如果有则自动更名。然后根据用户是否设置了IgnoreOverScanArea选项
    //获取对应的SUBFRAME，然后保存
    //保存文件尺寸的所有参数由全局变量IX.imageWidth, ix.imageHeight, ix.only.... 确定

    //判断文件是否存在
    while(QFile::exists(nameStr))
    {
        int a = nameStr.indexOf(".");
        int b = nameStr.length();

        for(int i=0; i<b; i++)
        {	//获取"."字符最后出现的位置
            QString Npos =  nameStr.mid(i,1);//第i个字符
            QString sample = ".";
            if(Npos.compare(sample) == 0)
            {
                a = i;
            }
        }

        nameStr = nameStr.left(a) + "-2" + nameStr.right(b-a);
        mainWidget->statusLabel_msg->setText(tr("Warn:File exist.Automatic Rename ") + nameStr);
    }

    //-----remove overscan area----
    int EffectiveX,EffectiveY,EffectiveW,EffectiveH;
//    IplImage *FitImg,*OnlyImg;
//    FitImg = cvCreateImage(cvSize(ix.FrameW ,ix.FrameH ), IPL_DEPTH_16U, 1 );
//    //FitImg->imageData = (char*)Buf;
//    memcpy(FitImg->imageData, Buf, FitImg->imageSize);
    if(Buf == NULL || ix.FrameW == 0 || ix.FrameH == 0)
    {
        OutputDebug("EZCAP | %s | %s | invalid image", __FILE__, __FUNCTION__);
        return false;
    }

    Mat FitImg, OnlyImg;
    FitImg.create(Size(ix.FrameW, ix.FrameH), CV_16UC1);
    memcpy(FitImg.data, Buf, (size_t)FitImg.cols * FitImg.rows * FitImg.elemSize());

    if(ix.IgnoreOverscan)//mainMenuBar->actIgnoreOverScanArea->isChecked())
    {
        EffectiveX = ix.EffectiveX;
        EffectiveY = ix.EffectiveY;
        EffectiveW = ix.EffectiveW;
        EffectiveH = ix.EffectiveH;
    }
    else
    {
        EffectiveX = 0;
        EffectiveY = 0;
        EffectiveW = ix.FrameW ;
        EffectiveH = ix.FrameH ;
    }
    if(EffectiveW <= 0 || EffectiveH <= 0 ||
       EffectiveX < 0 || EffectiveY < 0 ||
       EffectiveX + EffectiveW > (int)ix.FrameW ||
       EffectiveY + EffectiveH > (int)ix.FrameH)
    {
        OutputDebug("EZCAP | %s | %s | invalid overscan area", __FILE__, __FUNCTION__);
        FitImg.release();
        return false;
    }
//    OnlyImg = cvCreateImage(cvSize(EffectiveW,EffectiveH), IPL_DEPTH_16U, 1 );
    OnlyImg.create(Size(EffectiveW, EffectiveH), CV_16UC1);

//    cvSetImageROI(FitImg, cvRect(EffectiveX,EffectiveY,EffectiveW,EffectiveH));
//    cvCopy(FitImg, OnlyImg, NULL);
//    cvResetImageROI(FitImg);
    Mat matRoi = FitImg(Rect(EffectiveX,EffectiveY,EffectiveW,EffectiveH));
    matRoi.copyTo(OnlyImg);
    matRoi.release();
    //----end----

    fitsfile *fptr;
    int status = 0;//, ii, jj;
    long  fpixel = 1, naxis = 2, nelements;//, exposure;
    long naxes[2] = {EffectiveW, EffectiveH };
    char ss[FLEN_VALUE];
    char keywords[FLEN_KEYWORD];
    char description[FLEN_COMMENT];

    status = createFitsOnDisk(&fptr, nameStr);
    if(status != 0 || fptr == NULL)
    {
        OutputDebug("EZCAP | %s | %s | create failed, status = %d", __FILE__, __FUNCTION__, status);
        OnlyImg.release();
        FitImg.release();
        return false;
    }

    fits_create_img(fptr, USHORT_IMG, naxis, naxes, &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    //QString->QByteArray->char*  不可以str.toLatin1().data()这样一步完成，可能会出错
    //write fit header info
    QByteArray ba_key;
    QByteArray ba_value;
    QByteArray ba_desc;
    QString iKey = "";
    QString iValue = "";
    QString iDateType = "";
    QString iDesc = "";
    int keyCount = ui->tableWidget_fitHeader->verticalHeader()->count();
    for(int rownumber=0; rownumber<keyCount; rownumber++)
    {   //keywords is not ""
        if(ui->tableWidget_fitHeader->verticalHeaderItem(rownumber) == 0)
            continue;
        iKey = ui->tableWidget_fitHeader->verticalHeaderItem(rownumber)->text();
        if(iKey != "")
        {   //value
            if(ui->tableWidget_fitHeader->item(rownumber,0) == 0)
                iValue = "";
            else
                iValue = ui->tableWidget_fitHeader->item(rownumber,0)->text();
            //datetype
            if(ui->tableWidget_fitHeader->item(rownumber,1) == 0)
                iDateType = "TSTRING";
            else
                iDateType = ui->tableWidget_fitHeader->item(rownumber,1)->text();
            //description
            if(ui->tableWidget_fitHeader->item(rownumber,2) == 0)
                iDesc = "";
            else
                iDesc = ui->tableWidget_fitHeader->item(rownumber,2)->text();

            ba_key = iKey.toLatin1();
            copyFitField(keywords, (int)sizeof(keywords), ba_key);
            ba_value = iValue.toLatin1();
            copyFitField(ss, (int)sizeof(ss), ba_value);
            ba_desc = iDesc.toLatin1();
            copyFitField(description, (int)sizeof(description), ba_desc);

            if(iDateType.compare("TSTRING") == 0)
            {
                fits_update_key(fptr, TSTRING, keywords, &ss, description, &status);
                if(status != 0)
                    OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
            }
            else if(iDateType.compare("TINT") == 0)
            {
                if(iKey.compare("NAXIS") == 0 || iKey.compare("NAXIS1") == 0 || iKey.compare("NAXIS2") == 0)
                {
                }
                else
                {
                    bool ok;
                    int v = iValue.toInt(&ok, 10);
                    if(ok)
                    {
                        fits_update_key(fptr, TINT, keywords, &v, description, &status);
                        if(status != 0)
                            OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
                    }
                }
            }
            else if(iDateType.compare("TDOUBLE") == 0)
            {
                if(iKey.compare("BSCALE") == 0 || iKey.compare("BZERO") == 0)
                {
                    //BSCALE,BZERO这两个关键字暂不明白用法，似乎fit文件中不写入，在使用maximdl打开fit时也存在这两个键值
                    //而且采用下面方法写入BZERO键值，FITSIO会写失败，FITSIO status = 412  numerical overflow during implicit datatype conversion
                }
                else
                {
                    bool ok;
                    double v = iValue.toDouble(&ok);
                    if(ok)
                    {
                        fits_update_key(fptr, TDOUBLE, keywords, &v, description, &status);
                        if(status != 0)
                            OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
                    }
                }
            }
            else if(iDateType.compare("TLOGICAL") == 0)
            {
                fits_update_key(fptr, TLOGICAL, keywords, &ss, description, &status);
                if(status != 0)
                    OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
            }
        }
    }

    nelements = naxes[0] * naxes[1];

//    fits_write_img(fptr, TUSHORT, fpixel, nelements, &FitImg->imageData[0], &status);
    fits_write_img(fptr, TUSHORT, fpixel, nelements, &OnlyImg.data[0], &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    fits_close_file(fptr, &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

//    FitImg->imageData = 0;
//    OnlyImg->imageData = 0;
//    cvReleaseImage(&OnlyImg);
//    cvReleaseImage(&FitImg);
    OnlyImg.release();
    FitImg.release();
    return QFile::exists(nameStr);
}

/**
 * @brief FitHeader::FITwrite_Common   标准FIT保存函数，不考虑ignoreOverScanArea的影响
 * @param filename
 * @param ImageWidth
 * @param ImageHeight
 * @param Buf
 */
bool FitHeader::FITwrite_Common(QString filename, int ImageWidth, int ImageHeight, unsigned char *Buf)
{
    OutputDebug("EZCAP | %s | %s | filename = %s", __FILE__, __FUNCTION__, qPrintable(filename));
    //判断文件是否存在
    while(QFile::exists(filename))
    {
        int a = filename.indexOf(".");
        int b = filename.length();

        for(int i=0; i<b; i++)
        {	//获取"."字符最后出现的位置
            QString Npos =  filename.mid(i,1);//第i个字符
            QString sample = ".";
            if(Npos.compare(sample) == 0)
            {
                a = i;
            }
        }

        filename = filename.left(a) + "-2" + filename.right(b-a);
        mainWidget->statusLabel_msg->setText(tr("Warn:File exist.Automatic Rename ") + filename);
    }

    OutputDebug("EZCAP | %s | %s | filename = %s", __FILE__, __FUNCTION__, qPrintable(filename));

//    IplImage *FitImg;
//    FitImg = cvCreateImage(cvSize(ImageWidth,ImageHeight), IPL_DEPTH_16U, 1);
//    FitImg->imageData = (char*)Buf;
    if(Buf == NULL || ImageWidth <= 0 || ImageHeight <= 0)
    {
        OutputDebug("EZCAP | %s | %s | invalid image", __FILE__, __FUNCTION__);
        return false;
    }

    Mat FitImg;
    FitImg.create(Size(ImageWidth, ImageHeight), CV_16UC1);
    memcpy(FitImg.data, Buf, (size_t)ImageWidth * (size_t)ImageHeight * (size_t)FitImg.elemSize());

    fitsfile *fptr = NULL;
    int status;//, ii, jj;
    long fpixel = 1, naxis = 2, nelements;//, exposure;
    long naxes[2] = {ImageWidth, ImageHeight};
    char ss[FLEN_VALUE];
    char keywords[FLEN_KEYWORD];
    char description[FLEN_COMMENT];

    status = createFitsOnDisk(&fptr, filename);
    if(status != 0 || fptr == NULL)
    {
        OutputDebug("EZCAP | %s | %s | create failed, status = %d", __FILE__, __FUNCTION__, status);
        FitImg.release();
        return false;
    }

    fits_create_img(fptr, USHORT_IMG, naxis, naxes, &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    //write fit header info
    QByteArray ba_key;
    QByteArray ba_value;
    QByteArray ba_desc;
    QString iKey = "";
    QString iValue = "";
    QString iDateType = "";
    QString iDesc = "";
    int keyCount = ui->tableWidget_fitHeader->verticalHeader()->count();
    for(int rownumber=0; rownumber<keyCount; rownumber++)
    {   //keywords is not ""
        if(ui->tableWidget_fitHeader->verticalHeaderItem(rownumber) == 0)
            continue;
        iKey = ui->tableWidget_fitHeader->verticalHeaderItem(rownumber)->text();
        if(iKey != "")
        {   //value
            if(ui->tableWidget_fitHeader->item(rownumber,0) == 0)
                iValue = "";
            else
                iValue = ui->tableWidget_fitHeader->item(rownumber,0)->text();
            //datetype
            if(ui->tableWidget_fitHeader->item(rownumber,1) == 0)
                iDateType = "TSTRING";
            else
                iDateType = ui->tableWidget_fitHeader->item(rownumber,1)->text();
            //description
            if(ui->tableWidget_fitHeader->item(rownumber,2) == 0)
                iDesc = "";
            else
                iDesc = ui->tableWidget_fitHeader->item(rownumber,2)->text();

            ba_key = iKey.toLatin1();
            copyFitField(keywords, (int)sizeof(keywords), ba_key);
            ba_value = iValue.toLatin1();
            copyFitField(ss, (int)sizeof(ss), ba_value);
            ba_desc = iDesc.toLatin1();
            copyFitField(description, (int)sizeof(description), ba_desc);

            if(iDateType.compare("TSTRING") == 0)
            {
                fits_update_key(fptr, TSTRING, keywords, &ss, description, &status);
                if(status != 0)
                    OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
            }
            else if(iDateType.compare("TINT") == 0)
            {
                if(iKey.compare("NAXIS") == 0 || iKey.compare("NAXIS1") == 0 || iKey.compare("NAXIS2") == 0)
                {
                }
                else
                {
                    bool ok;
                    int v = iValue.toInt(&ok, 10);
                    if(ok)
                    {
                        fits_update_key(fptr, TINT, keywords, &v, description, &status);
                        if(status != 0)
                            OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
                    }
                }
            }
            else if(iDateType.compare("TDOUBLE") == 0)
            {
                if(iKey.compare("BSCALE") == 0 || iKey.compare("BZERO") == 0)
                {
                    //BSCALE,BZERO这两个关键字暂不明白用法，似乎fit文件中不写入，在使用maximdl打开fit时也存在这两个键值
                    //而且采用下面方法写入BZERO键值，FITSIO会写失败，FITSIO status = 412  numerical overflow during implicit datatype conversion
                }
                else
                {
                    bool ok;
                    double v = iValue.toDouble(&ok);
                    if(ok)
                    {
                        fits_update_key(fptr, TDOUBLE, keywords, &v, description, &status);
                        if(status != 0)
                            OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
                    }
                }
            }
            else if(iDateType.compare("TLOGICAL") == 0)
            {
                fits_update_key(fptr, TLOGICAL, keywords, &ss, description, &status);
                if(status != 0)
                    OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
            }
        }
    }

    nelements = naxes[0] * naxes[1];

//    fits_write_img(fptr, TUSHORT, fpixel, nelements, &FitImg->imageData[0], &status);
    fits_write_img(fptr, TUSHORT, fpixel, nelements, &FitImg.data[0], &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    fits_close_file(fptr, &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

//    FitImg->imageData=0;
//    cvReleaseImage(&FitImg);
    FitImg.release();
    return QFile::exists(filename);
}

/* 一条 80 列 FITS 卡片：关键字 8 列 + "= " + 20 列值 + " / 注释" */
static QByteArray fitsCardText(const QString &key, const QString &value20, const QString &comment)
{
    QString card = key.leftJustified(8, QLatin1Char(' '), true) + QLatin1String("= ") + value20;

    if(!comment.isEmpty())
        card += QLatin1String(" / ") + comment;

    if(card.length() < 80)
        card = card.leftJustified(80, QLatin1Char(' '), true);
    else
        card = card.left(80);

    return card.toLatin1();
}

static QString fitsIntText(qint64 v)
{
    return QString::number(v).rightJustified(20, QLatin1Char(' '));
}

static QString fitsStringText(const QString &s)
{
    QString v = s;
    v.replace(QLatin1Char('\''), QLatin1Char(' '));    //FITS 字符串里的单引号用空格代替
    return QStringLiteral("'%1'").arg(v).leftJustified(20, QLatin1Char(' '), true);
}

static QString fitsDoubleText(double v)
{
    //FITS 的浮点指数用 D 表示（如 2.0D-01），cfitsio 写 TDOUBLE 也是这个格式
    return QString::number(v, 'E', 10).replace(QLatin1Char('E'), QLatin1Char('D'))
            .rightJustified(20, QLatin1Char(' '));
}

static QString fitsLogicalText(bool v)
{
    return QString(v ? QLatin1String("T") : QLatin1String("F")).rightJustified(20, QLatin1Char(' '));
}

/*
 * 生成 2880 字节对齐的 FITS 头，供高速存盘线程直接写文件头（线程里不碰 Qt 控件）。
 * 结构关键字与 FITwrite_Live() 用 cfitsio 写出来的一致：16 位加 BZERO=32768 / BSCALE=1，
 * 之后再追加表格里用户配置的关键字（跳过重复的结构关键字）。
 */
QByteArray FitHeader::buildLiveHeaderBlock(int ImageWidth, int ImageHeight, int ImageBpp, int ImageChannel)
{
    const bool color = (ImageChannel == 3);

    QByteArray block;
    block += fitsCardText(QStringLiteral("SIMPLE"), fitsLogicalText(true), QString());
    block += fitsCardText(QStringLiteral("BITPIX"), fitsIntText(ImageBpp == 8 ? 8 : 16), QString());
    block += fitsCardText(QStringLiteral("NAXIS"),  fitsIntText(color ? 3 : 2), QString());
    block += fitsCardText(QStringLiteral("NAXIS1"), fitsIntText(ImageWidth), QString());
    block += fitsCardText(QStringLiteral("NAXIS2"), fitsIntText(ImageHeight), QString());

    if(color)
        block += fitsCardText(QStringLiteral("NAXIS3"), fitsIntText(3), QString());

    if(ImageBpp != 8)
    {
        block += fitsCardText(QStringLiteral("BZERO"),  fitsIntText(32768), QString());
        block += fitsCardText(QStringLiteral("BSCALE"), fitsIntText(1), QString());
    }

    block += fitsCardText(QStringLiteral("EXTEND"), fitsLogicalText(true), QString());

    const QStringList reserved = QStringList() << "SIMPLE" << "BITPIX" << "NAXIS" << "NAXIS1"
                                               << "NAXIS2" << "NAXIS3" << "BZERO" << "BSCALE"
                                               << "EXTEND" << "END";

    const int keyCount = ui->tableWidget_fitHeader->verticalHeader()->count();
    for(int row = 0; row < keyCount; row++)
    {
        if(ui->tableWidget_fitHeader->verticalHeaderItem(row) == NULL)
            continue;

        const QString key = ui->tableWidget_fitHeader->verticalHeaderItem(row)->text().trimmed();
        if(key.isEmpty() || reserved.contains(key, Qt::CaseInsensitive))
            continue;

        QTableWidgetItem *valueItem = ui->tableWidget_fitHeader->item(row, 0);
        const QString value = (valueItem == NULL) ? QString() : valueItem->text().trimmed();
        if(value.isEmpty())
            continue;

        QTableWidgetItem *typeItem = ui->tableWidget_fitHeader->item(row, 1);
        const QString type = (typeItem == NULL) ? QStringLiteral("TSTRING") : typeItem->text();

        QTableWidgetItem *descItem = ui->tableWidget_fitHeader->item(row, 2);
        const QString desc = (descItem == NULL) ? QString() : descItem->text();

        if(type.compare("TINT") == 0)
        {
            bool ok = false;
            const qint64 v = value.toLongLong(&ok);
            if(ok)
                block += fitsCardText(key, fitsIntText(v), desc);
        }
        else if(type.compare("TDOUBLE") == 0)
        {
            bool ok = false;
            const double v = value.toDouble(&ok);
            if(ok)
                block += fitsCardText(key, fitsDoubleText(v), desc);
        }
        else if(type.compare("TLOGICAL") == 0)
        {
            const bool v = (value.compare("T", Qt::CaseInsensitive) == 0) ||
                           (value.compare("true", Qt::CaseInsensitive) == 0) ||
                           (value.compare("1") == 0);
            block += fitsCardText(key, fitsLogicalText(v), desc);
        }
        else
        {
            block += fitsCardText(key, fitsStringText(value), desc);
        }
    }

    block += QStringLiteral("END").leftJustified(80, QLatin1Char(' '), true).toLatin1();

    const int remain = block.size() % 2880;
    if(remain != 0)
        block.append(QByteArray(2880 - remain, ' '));

    return block;
}

void FitHeader::FITwrite_Live(QString filename, int ImageWidth, int ImageHeight, int ImageBpp, int ImageChannel, unsigned char *Buf)
{
    fitsfile *fptr;
    int  status = 0;//, ii, jj;
    char ss[FLEN_VALUE];
    char keywords[FLEN_KEYWORD];
    char description[FLEN_COMMENT];

    int  bitpix = 0, datatype = 0;
    long naxis = 0, nelements = 0;//维数, 数据长度
    long naxesColor[3] = {ImageWidth, ImageHeight, ImageChannel};
    long fpixel = 1;

    if(ImageBpp == 8 && ImageChannel == 1)
    {
        bitpix    = BYTE_IMG;
        naxis     = 2;
        nelements = naxesColor[0] * naxesColor[1];
        datatype  = TBYTE;
    }
    else if(ImageBpp == 16 && ImageChannel == 1)
    {
        bitpix    = USHORT_IMG;
        naxis     = 2;
        nelements = naxesColor[0] * naxesColor[1];
        datatype  = TUSHORT;
    }
    else if(ImageBpp == 8 && ImageChannel == 3)
    {
        bitpix    = BYTE_IMG;
        naxis     = 3;
        nelements = naxesColor[0] * naxesColor[1] * naxesColor[2];
        datatype  = TBYTE;
    }
    else if(ImageBpp == 16 && ImageChannel == 3)
    {
        bitpix    = USHORT_IMG;
        naxis     = 6;
        nelements = naxesColor[0] * naxesColor[1] * naxesColor[2];
        datatype  = TUSHORT;
    }
    else
    {

    }

    status = createFitsOnDisk(&fptr, filename);
    if(status != 0 || fptr == NULL)
    {
        OutputDebug("EZCAP | %s | %s | create failed, status = %d", __FILE__, __FUNCTION__, status);
        return;
    }

    fits_create_img(fptr, bitpix, naxis, naxesColor, &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    //write fit header info
    QByteArray ba_key;
    QByteArray ba_value;
    QByteArray ba_desc;
    QString iKey = "";
    QString iValue = "";
    QString iDateType = "";
    QString iDesc = "";
    int keyCount = ui->tableWidget_fitHeader->verticalHeader()->count();
    for(int rownumber=0; rownumber<keyCount; rownumber++)
    {   //keywords is not ""
        if(ui->tableWidget_fitHeader->verticalHeaderItem(rownumber) == 0)
            continue;
        iKey = ui->tableWidget_fitHeader->verticalHeaderItem(rownumber)->text();
        if(iKey != "")
        {   //value
            if(ui->tableWidget_fitHeader->item(rownumber,0) == 0)
                iValue = "";
            else
                iValue = ui->tableWidget_fitHeader->item(rownumber,0)->text();
            //datetype
            if(ui->tableWidget_fitHeader->item(rownumber,1) == 0)
                iDateType = "TSTRING";
            else
                iDateType = ui->tableWidget_fitHeader->item(rownumber,1)->text();
            //description
            if(ui->tableWidget_fitHeader->item(rownumber,2) == 0)
                iDesc = "";
            else
                iDesc = ui->tableWidget_fitHeader->item(rownumber,2)->text();

            ba_key = iKey.toLatin1();
            copyFitField(keywords, (int)sizeof(keywords), ba_key);
            ba_value = iValue.toLatin1();
            copyFitField(ss, (int)sizeof(ss), ba_value);
            ba_desc = iDesc.toLatin1();
            copyFitField(description, (int)sizeof(description), ba_desc);

            if(iDateType.compare("TSTRING") == 0)
            {
                fits_update_key(fptr, TSTRING, keywords, &ss, description, &status);
                if(status != 0)
                    OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
            }
            else if(iDateType.compare("TINT") == 0)
            {
                if(iKey.compare("NAXIS") == 0 || iKey.compare("NAXIS1") == 0 || iKey.compare("NAXIS2") == 0)
                {
                }
                else
                {
                    bool ok;
                    int v = iValue.toInt(&ok, 10);
                    if(ok)
                    {
                        fits_update_key(fptr, TINT, keywords, &v, description, &status);
                        if(status != 0)
                            OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
                    }
                }
            }
            else if(iDateType.compare("TDOUBLE") == 0)
            {
                if(iKey.compare("BSCALE") == 0 || iKey.compare("BZERO") == 0)
                {
                    //BSCALE,BZERO这两个关键字暂不明白用法，似乎fit文件中不写入，在使用maximdl打开fit时也存在这两个键值
                    //而且采用下面方法写入BZERO键值，FITSIO会写失败，FITSIO status = 412  numerical overflow during implicit datatype conversion
                }
                else
                {
                    bool ok;
                    double v = iValue.toDouble(&ok);
                    if(ok)
                    {
                        fits_update_key(fptr, TDOUBLE, keywords, &v, description, &status);
                        if(status != 0)
                            OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
                    }
                }
            }
            else if(iDateType.compare("TLOGICAL") == 0)
            {
                fits_update_key(fptr, TLOGICAL, keywords, &ss, description, &status);
                if(status != 0)
                    OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);
            }
        }
    }

    unsigned char *bufConvert = (unsigned char *)malloc(ImageWidth*ImageHeight*ImageBpp*ImageChannel/8);
    if(ImageChannel == 3)
        for(int i = 0; i < ImageChannel; i ++)
            for(int j = 0; j < ImageWidth*ImageHeight; j++)
                bufConvert[j+ImageWidth*ImageHeight*i] = Buf[3*j+ImageChannel-i-1];
    else
        memcpy(bufConvert, Buf, ImageWidth*ImageHeight*ImageBpp*ImageChannel/8);

    fits_write_img(fptr, datatype, fpixel, nelements, &bufConvert[0], &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    fits_close_file(fptr, &status);
    if(status != 0)
        OutputDebug("EZCAP | %s | %s | status = %d", __FILE__, __FUNCTION__, status);

    free(bufConvert);
}

void FitHeader::resetUI()
{
    ui->retranslateUi(this);//

    //设置tableWidget左上角CornerButton text
    //Qt中API没有提供直接的访问方式,可以通过findChild()来定位到该按钮,然后设置其文本及显示宽度.
    QAbstractButton *btn = ui->tableWidget_fitHeader->findChild<QAbstractButton*>();
    if (btn)
    {
        btn->setText(tr("Keyword"));
        btn->setStyleSheet("color:white;font:12px Tahoma;");//设置text颜色，字体，大小（位置设置似乎无效）

        btn->installEventFilter(this);//添加事件过滤注册，用于实现设置cornerButton的text,color,positon等

        // adjust the width of the vertical header to match the preferred corner button width
        // (unfortunately QAbstractButton doesn't implement any size hinting functionality)
        QStyleOptionHeader opt;
        opt.text = btn->text();
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
        QSize s = (btn->style()->sizeFromContents(QStyle::CT_HeaderSection, &opt, QSize(), btn).expandedTo(QSize(60, 20)));
#else
        QSize s = (btn->style()->sizeFromContents(QStyle::CT_HeaderSection, &opt, QSize(), btn).expandedTo(QApplication::globalStrut()));
#endif
        if (s.isValid())
           ui->tableWidget_fitHeader->verticalHeader()->setMinimumWidth(s.width());
    }
}

void FitHeader::camera_connected()
{
    QString iKey = "";
    int rowN = ui->tableWidget_fitHeader->rowCount();
    for(int i=0; i<rowN; i++)
    {
        iKey = ui->tableWidget_fitHeader->verticalHeaderItem(i)->text();
        if(iKey == "XPIXSZ")
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.CCD_PixelW)));
        }
        else if(iKey == "YPIXSZ")
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.CCD_PixelH)));
        }
        else if(iKey == "CAMERA")
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(ix.CamModel));
        }
    }
}

void FitHeader::fitHeaderInfo_changed()
{
    QString iKey = "";
    int rowN = ui->tableWidget_fitHeader->rowCount();
    for(int i=0; i<rowN; i++)
    {
        iKey = ui->tableWidget_fitHeader->verticalHeaderItem(i)->text();

        if(iKey.compare("BITPIX") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.Bits)));
        }
        else if(iKey.compare("NAXIS1") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.FrameW)));
        }
        else if(iKey.compare("NAXIS2") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.FrameH)));
        }
        else if(iKey.compare("DATE-OBS") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(ix.dateOBS));
        }
        else if(iKey.compare("ExpTime") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.ExpTime/1000.0)));  //unit: s
        }
        else if(iKey.compare("EXPOSURE") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.ExpTime/1000.0))); //unit: s
        }
        else if(iKey.compare("Gain") == 0)
        {
            if(ix.Gain_Fun)
                ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.Gain)));
        }
        else if(iKey.compare("Offset") == 0)
        {
            if(ix.Offset_Fun)
                ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.Offset)));
        }
        else if(iKey.compare("SET-TEMP") == 0)
        {
            if(ix.Cooler_Fun)
                ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.Temp_Target, 'f', 1)));
        }
        else if(iKey.compare("CCD-TEMP") == 0)
        {
            if(ix.Cooler_Fun)
                ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.Temp_Now, 'f', 1)));
        }
        else if(iKey.compare("XBINNING") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.BinX)));
        }
        else if(iKey.compare("YBINNING") == 0)
        {
            ui->tableWidget_fitHeader->setItem(i, 0, new QTableWidgetItem(QString::number(ix.BinY)));
        }
    }
}

