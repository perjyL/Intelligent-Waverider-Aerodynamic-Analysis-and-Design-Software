#pragma once

#include <QMdiSubWindow>
#include <QWidget>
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
#include <QProgressDialog>
#include <QMovie>

#include "ApplicationCommon.h"


// 1. 
class DesignAnalysisDialog : public QWidget
{
    Q_OBJECT

        // 1. 类型声明
        struct WaveRiderMeta {
        int  itype;
        int  ifct;
        const char* baseDat;
    };

    // 2. 静态表与访问函数
    static const QVector<WaveRiderMeta> META;
    WaveRiderMeta currentMeta() const;
public:
    explicit DesignAnalysisDialog(QWidget* parent = nullptr);
    ~DesignAnalysisDialog();

    QString caseDir() const { return m_caseDir; }

    void setCaseDir(const QString& d) { m_caseDir = d; } 
    void setAutoAnalysisAfterDesign(bool on) { m_autoAnalysis = on; }

    bool m_isDesignDone = false;   // 设计成功标志
    bool m_autoAnalysis = false;

public:
    QLineEdit* streamlineCountEdit = nullptr;
    QLineEdit* flowEdit = nullptr;
    QComboBox* typeCombo = nullptr;



signals:
    void designFinished();   // 设计完成

public slots:

    void onNewCase();
    void onDesign();
    void onAnalysis();
    void onExportGeometry();
    void onSaveXml();
    void onLoadXml();
    void runDesignPhase();  // 真正执行设计阶段
    void ensureCaseDir();   // 确保目录存在并创建 .wr
    bool isDesignDone() const { return m_isDesignDone; }   // 直接读标志
    void exportGeometry(int type, const QString& path);    // 导出新接口
    void onTypeChanged(int index);

private:
    void startBusy();
    void stopBusy();
    void runGenIccfctCenter(const QStringList& args, std::function<void(bool)> onDone);
    void runLowerProcessor(int nStr, int nFlow, std::function<void(bool)> onDone);
    void continueAfterIccDatReady();  // 基准流场就绪后继续

private:
    //void log(const QString& s) { outputLog->append(s); }
    
    //void setCaseDir(const QString& d) { m_caseDir = d; }
    QToolBox* toolBox;

    /* ---------- 控件 ---------- */
    QWidget* internalWidget = nullptr;
    QTextEdit* outputLog = nullptr;
    QString m_caseDir = nullptr;
    QProcess* proc = nullptr;

    /* 模块1 乘波体设计 */
    //QComboBox* typeCombo = nullptr;
    QLineEdit* machEdit = nullptr;
    QLineEdit* shockAngleEdit = nullptr;
    QLineEdit* lengthEdit = nullptr;

    /* 模块2 流线追踪 */
    QLineEdit* timeStepEdit = nullptr;
    //QLineEdit* streamlineCountEdit = nullptr;
    QLineEdit* nonDimLengthEdit = nullptr;
    QLineEdit* lengthTolEdit = nullptr;

    /* 模块3 圆锥流场计算 */
    QButtonGroup* calcGroup = nullptr;
    QLineEdit* angleTolEdit = nullptr;
    QLineEdit* stepEdit = nullptr;

    /* 模块4 气动分析 */
    QComboBox* viscousCombo = nullptr;
    //QLineEdit* flowEdit = nullptr;
    QLineEdit* spanEdit = nullptr;
    QLineEdit* pEdit = nullptr;
    QLineEdit* tEdit = nullptr;

    /* 模块5 输出设置 */
    QComboBox* fileTypeCombo = nullptr;
    QComboBox* exportCombo = nullptr;

    /* 模块6/7 单后掠角*/
    QLineEdit* backAngleEdit = nullptr;
    QLineEdit* curveRatioEdit = nullptr;
    QGroupBox* wideSpeedGroup = nullptr;
    QLineEdit* backAngleEdit1 = nullptr;
    QLineEdit* curveRatioEdit1 = nullptr;
    QLabel* backAngleLabel1;
    QLabel* curveRatioLabel1;
    QLabel* unitSingleAngle;   // 单后掠角单位 °

    // 双后掠角输入框
    QLineEdit* backAngle1Edit2;   // 第一后掠角
    QLineEdit* backAngle2Edit2;   // 第二后掠角
    QLineEdit* curveRatioEdit2;   // 曲线头部比例
    QLineEdit* firstSweepRatioEdit; // 第一后掠比例
    QLabel* backAngle1Label2;
    QLabel* backAngle2Label2;
    QLabel* curveRatioLabel2;
    QLabel* firstSweepRatioLabel;
    QLabel* unitFirstAngle;    // 第一后掠角单位 °
    QLabel* unitSecondAngle;   // 第二后掠角单位 °



    QStringList currentParamXml() const;
    bool writeExampleXml(const QString& xmlPath);

    QString timeStamp() const;
    void log(const QString& s);

    QString baseDatFileName() const;   // 根据类型返回默认基准文件名

    void writeStrmLinInputAndRun(int itype, int ifct);

    QProgressBar* m_progress;
};
