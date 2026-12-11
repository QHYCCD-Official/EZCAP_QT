#ifndef THREADTEMPCONTROL_H
#define THREADTEMPCONTROL_H

#include <QThread>
#include <QPoint>
#include <QVector>
#include <QImage>
#include <atomic>

class ThreadTempControl : public QThread
{
    Q_OBJECT
public:
    explicit ThreadTempControl(QObject *parent = 0);
    ~ThreadTempControl();

    bool TESTED_PID = false;

signals:
    void displayReady(double temperature, double pwm, double humidity, double pressure,
                      double fpgaTemperature, bool humidityUpdated, bool pressureUpdated,
                      const QImage &plot);

public slots:

private slots:
    void refreshControlInputs();
    void updateDisplay(double temperature, double pwm, double humidity, double pressure,
                       double fpgaTemperature, bool humidityUpdated, bool pressureUpdated,
                       const QImage &plot);

private:
    // Widget inputs are sampled only on the GUI thread.
    std::atomic<int> requestedPwm{0};
    std::atomic<int> requestedTemperature{0};
    std::atomic<double> requestedP{0.0};
    std::atomic<double> requestedI{0.0};
    std::atomic<double> requestedD{0.0};
    std::atomic<bool> quitFlag{false};
    bool quittedFlag = false;
    std::atomic<bool> suspendFlag{false};
    std::atomic<bool> suspendedFlag{false};
    bool Flag_Timer = false;
    int CurveX;
    int posX_tempImg;//温度曲线图的起始点坐标
    int posY_tempImg;
    int posX_tempImg_RH;//湿度曲线图起始点坐标
    int posY_tempImg_RH;
    int posX_tempImg_Press;//压力曲线图起始点坐标
    int posY_tempImg_Press;
    QPoint *pointTemp;
    QPoint *pointHumidity;
    QPoint *pointPressure;
    int pointIndex = 0;
    int pointX = 0;

    double DegreeToR(double degree);
    double RToDegree(double R);
    double DegreeTomV(double degree);
    double mVToDegree(double V);

public:
    void run();
    void stop();
    void suspend();
    bool suspendForUpgrade(int timeoutMs, bool &resumeRequired);
    void resume();
};

#endif
