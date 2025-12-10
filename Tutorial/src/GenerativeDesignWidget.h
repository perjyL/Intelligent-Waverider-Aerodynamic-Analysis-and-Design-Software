#pragma once
#include <QWidget>

#include <QMdiSubWindow>
#include <QProcess>
#include <QFile>
#include <QDir>
#include <QTextStream>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QButtonGroup>
#include <QRadioButton>
#include <QCheckBox>
#include <QLineEdit>
#include <QComboBox>
#include <QTextEdit>
#include <QPushButton>
#include <QGroupBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QLabel>
#include <QFileDialog>
#include <QMessageBox>
#include <QCoreApplication>
#include <QToolBox>
#include <QSlider>
#include <QProgressBar>

#include <TopoDS_Shape.hxx>

#include "ApplicationCommon.h"

QT_BEGIN_NAMESPACE
class QComboBox;
class QLineEdit;
class QTextEdit;
QT_END_NAMESPACE

class GenerativeDesignWidget : public QWidget
{
    Q_OBJECT
public:
    explicit GenerativeDesignWidget(QWidget* parent = nullptr);
    ~GenerativeDesignWidget() = default;

    /* 与 DesignAnalysisDialog 保持一致，方便主窗口统一调用 */
    void  log(const QString& s);
    QString caseDir() const { return m_caseDir; }
    void  setCaseDir(const QString& d) { m_caseDir = d; }

signals:
    void designFinished(const TopoDS_Shape& shape);

public slots:
    void onDesign();           // 生成几何
    void onAnalysis();         // 空实现，保持接口
    void onExportGeometry();   // 空实现
    void onSaveXml();          // 把参数写xml
    void onLoadXml();          // 读xml并刷新界面
    void onNewCase();          // 新建算例目录

    void onCganFinished(int code);   // CGAN 结束后写文件并继续后续

    // 辅助槽
    void onSliderValueChanged();      // slider 的值发生变化 -> 更新 label
    void updateSliderRanges(int model); // 根据模型切换范围

    void handleCSTParameters(int exitCode);

    void runGenWaverider();




private:
    struct ParamControl {
        QSlider* slider = nullptr;
        QLabel* valueLabel = nullptr;
        double minVal = 0.0;
        double maxVal = 1.0;
    };

    QMap<QString, ParamControl> m_params;
    QComboBox* m_typeCombo = nullptr;
    QLineEdit* m_lengthEdit = nullptr;
    QTextEdit* m_log = nullptr;
    QString    m_caseDir;

    // 运行外部进程相关
    QProcess* m_process = nullptr;
    QProgressBar* m_progress = nullptr;

    bool m_designDone = false;


    bool ensureCaseDir();
    void runDesignPhase();               // 真正的设计链
    void writeStrmLinInputAndRun(int itype, int ifct);
    void continueAfterIccDatReady();     // icc 计算完继续
    bool writeExampleXml(const QString& filePath);
    bool isDesignDone() const { return m_designDone; }


    void startBusy();
    void stopBusy();

    /* 锥导乘波体专用 */
    void generateFctDat(double a_y, double b_y, double t);  // 生成 fct.dat
    struct Point{ double x,y; };
    Point paramsToPoints(double a_y, double b_y, double t, int idx); // idx=0 返回 a，1 返回 c，2 返回 b
    void  fitCubic  (const Point& a, const Point& c, const Point& b, double& A, double& B, double& C, double& D);
    double cubicEval(const double coeffs[4], double x);

};

