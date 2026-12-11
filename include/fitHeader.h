#ifndef FITHEADER_H
#define FITHEADER_H

#include <QDialog>
#include <QItemSelection>

namespace Ui {
class FitHeader;
}

class FitHeader : public QDialog
{
    Q_OBJECT

public:
    explicit FitHeader(QWidget *parent = 0);
    ~FitHeader();

    void saveAsCSV(QString name);
    void loadCSV(QString fileName);
    void FITRead(QString nameStr, long length, unsigned char *Buf);
    int FITRead_Common(QString filename, uint32_t *ImgW, uint32_t *ImgH, uint32_t *ImgB, uint32_t *ImgC, uint8_t *ImgData);
    bool FITWrite(QString nameStr,unsigned char *Buf);
    bool FITwrite_Common(QString filename, int ImageWidth, int ImageHeight, unsigned char *Buf);
    void FITwrite_Live(QString filename, int ImageWidth, int ImageHeight, int ImageBpp, int ImageChannel, unsigned char *Buf);

    /*
     * 生成一份 2880 字节对齐的 FITS 头（含 SIMPLE/BITPIX/NAXIS* 等结构关键字和
     * 表格里用户配置的关键字），供高速存盘线程直接写文件头用。
     * 只能在 GUI 线程调用（要读表格控件）。
     */
    QByteArray buildLiveHeaderBlock(int ImageWidth, int ImageHeight, int ImageBpp, int ImageChannel);

    void initFitHeader();

private slots:
    void selectedRowChanged(const QItemSelection & selected, const QItemSelection & deselected);

    void on_pBtn_set_fitHeader_clicked();

    void on_pBtn_delete_fitHeader_clicked();

    void on_keyName_fitHeader_currentIndexChanged(int index);

    void resetUI();//recieve the changeLanguage signal

    void camera_connected();

    void fitHeaderInfo_changed();

protected:
    bool eventFilter(QObject *o, QEvent *e);

public:
    Ui::FitHeader *ui;

private:
    QStringList keyWords;
    QStringList values;
    QStringList dataTypes;
    QStringList descriptions;
};

extern class FitHeader *fitHeader_dialog;//define global class object

#endif // FITHEADER_H
