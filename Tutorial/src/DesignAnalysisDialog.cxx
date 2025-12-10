#include "DesignAnalysisDialog.h"

#include <Standard_WarningsDisable.hxx> // 禁用特定编译器警告
#include <QFrame>
#include <QMenuBar>
#include <QStatusBar>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMessageBox>
#include <QApplication>
#include <QSignalMapper>
#include <Standard_WarningsRestore.hxx> // 恢复编译器警告

#include <QFont>
#include <QFontDatabase>
#include <QDebug>
#include <QLabel>
#include <QTimer>

#include <Graphic3d_GraphicDriver.hxx> // 包含图形驱动类定义
#include <OpenGl_GraphicDriver.hxx> // 包含OpenGL图形驱动类定义
#include <OSD_Environment.hxx> // 包含环境变量类定义

#include <stdlib.h> // 包含标准库头文件，提供通用工具函数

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
#include <QFileDialog>
#include <QCoreApplication>
#include <QToolBox> 
#include <QPainter>
#include <QProgressDialog>
#include <QMovie>
#include <QDateTime>
#include <QProgressBar>
#include <QThread>
#include <QTimer>
#include <QDateTime>
#include <QProcess>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QComboBox>
#include <QPushButton>
#include <QMessageBox>


//bool isDesignDone = false;
bool m_isDesignDone = false;

// 1. 静态表定义（类外）
const QVector<DesignAnalysisDialog::WaveRiderMeta> DesignAnalysisDialog::META = {
    {1, 2, "fct.dat"},          // 0 锥导乘波体
    {2, 1, "icc.dat"},          // 1 楔导乘波体
    {4, 1, "icc.dat"},          // 2 密切锥乘波体
    {8, 5, "iccfctcenter.dat"}, // 3 单后掠角密切锥乘波体
    {8, 5, "iccfctcenter.dat" } // 4 双后掠角密切锥乘波体

};

// 2. 实现
DesignAnalysisDialog::WaveRiderMeta DesignAnalysisDialog::currentMeta() const
{
    int idx = typeCombo->currentIndex();
    if (idx < 0 || idx >= META.size()) idx = 0;
    return META.at(idx);
}


DesignAnalysisDialog::DesignAnalysisDialog(QWidget* parent)
    : QWidget(parent),
    proc(new QProcess(this))
{
    setWindowTitle(QStringLiteral("设计与气动分析"));
    setAttribute(Qt::WA_DeleteOnClose);          // 关闭后自动释放

    /* 1. 创建内层控件容器 */
    //internalWidget = new QWidget(this);
    //setWidget(internalWidget);

    /* 2. 控件初始化（与原来完全相同） */
    typeCombo = new QComboBox();
    typeCombo->addItems({ QStringLiteral("锥导乘波体"),
                          QStringLiteral("楔导乘波体"),
                          QStringLiteral("密切锥乘波体"),
                          QStringLiteral("单后掠角乘波体"),
                          QStringLiteral("双后掠角乘波体") });
    machEdit = new QLineEdit("6.000");
    shockAngleEdit = new QLineEdit("12.500");
    lengthEdit = new QLineEdit("20.000");

    timeStepEdit = new QLineEdit("0.01");
    streamlineCountEdit = new QLineEdit("40");
    nonDimLengthEdit = new QLineEdit("1.0");
    lengthTolEdit = new QLineEdit("1e-6");

    angleTolEdit = new QLineEdit("1e-6");
    stepEdit = new QLineEdit("-5.0e-5");

    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &DesignAnalysisDialog::onTypeChanged);


    /* 单选按钮组 */
    calcGroup = new QButtonGroup(this);
    QRadioButton* calcRadio = new QRadioButton(QStringLiteral("计算"));
    QRadioButton* readRadio = new QRadioButton(QStringLiteral("读取"));
    calcRadio->setChecked(true);
    calcGroup->addButton(calcRadio, 1);
    calcGroup->addButton(readRadio, 0);

    viscousCombo = new QComboBox();
    viscousCombo->addItems({ QStringLiteral("无粘"), QStringLiteral("粘性") });
    flowEdit = new QLineEdit("100");
    spanEdit = new QLineEdit("100");
    //spanEdit->setReadOnly(true);
    pEdit = new QLineEdit("100");
    tEdit = new QLineEdit("100");

    fileTypeCombo = new QComboBox();
    fileTypeCombo->addItems({ "IGES", "STEP", "PLOT3D", "ICEM" });
    fileTypeCombo->setCurrentText("IGES");

    backAngleEdit = new QLineEdit("75");
    curveRatioEdit = new QLineEdit("0.1");
    backAngleEdit1 = new QLineEdit("75");
    curveRatioEdit1 = new QLineEdit("0.1");


    // 调整界面样式
    setStyleSheet(
        "QLineEdit, QComboBox{"
        "   min-height:30px;"       // 统一行高
        //"   max-width:280px;"       // 统一最大宽度
        "   font-size:13px;"        // 顺便调字体
        "}"
    );
    typeCombo->setFixedWidth(200);   // 下拉栏最宽
    viscousCombo->setFixedWidth(100);

    // 单
    QGridLayout* gWide = new QGridLayout(wideSpeedGroup);
    wideSpeedGroup = new QGroupBox(QStringLiteral("宽速域乘波体"));
    gWide->addWidget(new QLabel(QStringLiteral("后掠角")), 0, 0);
    gWide->addWidget(backAngleEdit1, 0, 1);
    gWide->addWidget(new QLabel(QStringLiteral("°")), 0, 2);
    gWide->addWidget(new QLabel(QStringLiteral("曲线比例")), 1, 0);
    gWide->addWidget(curveRatioEdit1, 1, 1);

    backAngleLabel1 = new QLabel(QStringLiteral("后掠角"));
    backAngleEdit1 = new QLineEdit("75");
    curveRatioLabel1 = new QLabel(QStringLiteral("曲线比例"));
    curveRatioEdit1 = new QLineEdit("0.1");

    // 初始隐藏
    backAngleLabel1->setVisible(false);
    backAngleEdit1->setVisible(false);
    curveRatioLabel1->setVisible(false);
    curveRatioEdit1->setVisible(false);


    // 双
    backAngle1Label2 = new QLabel(QStringLiteral("第一后掠角"));
    backAngle1Edit2 = new QLineEdit("75");
    backAngle2Label2 = new QLabel(QStringLiteral("第二后掠角"));
    backAngle2Edit2 = new QLineEdit("60");
    curveRatioLabel2 = new QLabel(QStringLiteral("曲线头部比例"));
    curveRatioEdit2 = new QLineEdit("0.1");
    firstSweepRatioLabel = new QLabel(QStringLiteral("第一后掠比例"));
    firstSweepRatioEdit = new QLineEdit("0.5");

    // 初始隐藏
    backAngle1Label2->setVisible(false);
    backAngle1Edit2->setVisible(false);
    backAngle2Label2->setVisible(false);
    backAngle2Edit2->setVisible(false);
    curveRatioLabel2->setVisible(false);
    curveRatioEdit2->setVisible(false);
    firstSweepRatioLabel->setVisible(false);
    firstSweepRatioEdit->setVisible(false);


    // 导出
    exportCombo = new QComboBox();
    exportCombo->addItems({ "IGES", "STEP", "PLOT3D", "ICEM" });

    outputLog = new QTextEdit();
    outputLog->setReadOnly(true);
    QGroupBox* outputBox = new QGroupBox(QStringLiteral("输出"));
    QVBoxLayout* outputLay = new QVBoxLayout(outputBox);
    outputLay->addWidget(outputLog);

    // 在构造函数末尾（所有布局完成后）
    m_progress = new QProgressBar(this);
    m_progress->setVisible(false);
    m_progress->setRange(0, 0);  // busy 动画
    outputLay->addWidget(m_progress);  // 你已经有了 outputLay



    /* 3. 布局（与原来相同，只是把 this 换成 internalWidget） */
    //QTabWidget* tab = new QTabWidget(internalWidget);
    //tab->setTabPosition(QTabWidget::West);   // 左侧竖排
    //tab->setUsesScrollButtons(false);
    //// 让左侧竖排标签的文字仍然横着写
    //tab->setStyleSheet(
    //    "QTabBar::tab {"
    //    "  min-width: 40px;"          // 给图标留一点宽
    //    "  padding: 10px 40px;"         // 上下多留空白，左右收紧
    //    "  writing-mode: horizontal-tb;"  // 强制横排文字
    //    "}");
    /* === 竖直工具箱 === */
    toolBox = new QToolBox(this);
    toolBox->setFrameShape(QFrame::NoFrame);



    /* 模块1 乘波体设计 */
    QGroupBox* m1 = new QGroupBox;
    QGridLayout* g1 = new QGridLayout(m1);
    g1->addWidget(new QLabel(QStringLiteral("类型")), 0, 0);
    g1->addWidget(typeCombo, 0, 1, 1, 2);
    g1->addWidget(new QLabel(QStringLiteral("马赫数")), 1, 0);
    g1->addWidget(machEdit, 1, 1);
    g1->addWidget(new QLabel(QStringLiteral("激波角")), 2, 0);
    g1->addWidget(shockAngleEdit, 2, 1);
    g1->addWidget(new QLabel(QStringLiteral("°")), 2, 2);
    g1->addWidget(new QLabel(QStringLiteral("实际长度")), 3, 0);
    g1->addWidget(lengthEdit, 3, 1);
    g1->addWidget(new QLabel(QStringLiteral("米")), 3, 2);
    //tab->addTab(m1, QStringLiteral("乘波体设计"));

    // 添加“后掠角”和“曲线比例”输入框（初始隐藏）
    unitSingleAngle = new QLabel(QStringLiteral("°"));
    unitFirstAngle = new QLabel(QStringLiteral("°"));
    unitSecondAngle = new QLabel(QStringLiteral("°"));

    unitSingleAngle->setVisible(false);
    unitFirstAngle->setVisible(false);
    unitSecondAngle->setVisible(false);

    // 单后掠
    g1->addWidget(backAngleLabel1, 4, 0);
    g1->addWidget(backAngleEdit1, 4, 1);
    g1->addWidget(unitSingleAngle, 4, 2);

    g1->addWidget(curveRatioLabel1, 5, 0);
    g1->addWidget(curveRatioEdit1, 5, 1);

    // 双后掠
    g1->addWidget(backAngle1Label2, 6, 0);
    g1->addWidget(backAngle1Edit2, 6, 1);
    g1->addWidget(unitFirstAngle, 6, 2);

    g1->addWidget(backAngle2Label2, 7, 0);
    g1->addWidget(backAngle2Edit2, 7, 1);
    g1->addWidget(unitSecondAngle, 7, 2);

    g1->addWidget(curveRatioLabel2, 8, 0);
    g1->addWidget(curveRatioEdit2, 8, 1);

    g1->addWidget(firstSweepRatioLabel, 9, 0);
    g1->addWidget(firstSweepRatioEdit, 9, 1);

    /* 模块2 流线追踪 */
    QGroupBox* m2 = new QGroupBox;
    QGridLayout* g2 = new QGridLayout(m2);
    g2->addWidget(new QLabel(QStringLiteral("时间步长")), 0, 0);
    g2->addWidget(timeStepEdit, 0, 1);
    g2->addWidget(new QLabel(QStringLiteral("s")), 0, 2);
    g2->addWidget(new QLabel(QStringLiteral("流线条数")), 1, 0);
    g2->addWidget(streamlineCountEdit, 1, 1);
    g2->addWidget(new QLabel(QStringLiteral("无量纲长度")), 2, 0);
    g2->addWidget(nonDimLengthEdit, 2, 1);
    g2->addWidget(new QLabel(QStringLiteral("长度容差")), 3, 0);
    g2->addWidget(lengthTolEdit, 3, 1);



    /* 模块3 圆锥流场计算 */
    QGroupBox* m3 = new QGroupBox;
    QVBoxLayout* v3 = new QVBoxLayout(m3);          // 整体三行，用垂直主布局

    /* 第1行：选项标签 + 两个单选按钮 */
    QHBoxLayout* row1 = new QHBoxLayout();
    row1->addWidget(new QLabel(QStringLiteral("选项")));
    row1->addWidget(calcRadio);
    row1->addWidget(readRadio);
    row1->addStretch();                             // 把后面顶到最左
    v3->addLayout(row1);

    /* 第2行：角度容差 */
    QHBoxLayout* row2 = new QHBoxLayout();
    row2->addWidget(new QLabel(QStringLiteral("角度容差")));
    row2->addWidget(angleTolEdit);
    row2->addStretch();
    v3->addLayout(row2);

    /* 第3行：推进步长 */
    QHBoxLayout* row3 = new QHBoxLayout();
    row3->addWidget(new QLabel(QStringLiteral("推进步长")));
    row3->addWidget(stepEdit);
    row3->addStretch();
    v3->addLayout(row3);

    v3->addStretch();                               // 把以上三行全部顶到顶部
    m3->setMinimumHeight(180);                      // 足够显示三行即可

    /* 模块4 气动分析 */
    QGroupBox* m4 = new QGroupBox;
    QGridLayout* g4 = new QGridLayout(m4);
    g4->addWidget(new QLabel(QStringLiteral("粘性")), 0, 0);
    g4->addWidget(viscousCombo, 0, 1, 1, 2);
    g4->addWidget(new QLabel(QStringLiteral("流向网格点数")), 1, 0);
    g4->addWidget(flowEdit, 1, 1);
    g4->addWidget(new QLabel(QStringLiteral("展向网格点数")), 2, 0);
    g4->addWidget(spanEdit, 2, 1);
    g4->addWidget(new QLabel(QStringLiteral("来流静压")), 3, 0);
    g4->addWidget(pEdit, 3, 1);
    g4->addWidget(new QLabel(QStringLiteral("Pa")), 3, 2);
    g4->addWidget(new QLabel(QStringLiteral("来流静温")), 4, 0);
    g4->addWidget(tEdit, 4, 1);
    g4->addWidget(new QLabel(QStringLiteral("K")), 4, 2);
    //tab->addTab(m4, QStringLiteral("气动分析"));

    /* 模块5 输出设置 */
    QGroupBox* m5 = new QGroupBox;
    QHBoxLayout* h5 = new QHBoxLayout(m5);
    h5->addWidget(new QLabel(QStringLiteral("几何文件类型")));
    h5->addWidget(fileTypeCombo);
    //tab->addTab(m5, QStringLiteral("输出设置"));


    g1->setAlignment(Qt::AlignLeft | Qt::AlignTop);   // m1 示例
    g2->setAlignment(Qt::AlignLeft | Qt::AlignTop);   // m2 示例
    v3->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    g4->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    h5->setAlignment(Qt::AlignLeft);                  // m5 原来是 QHBoxLayout
    
    ///* === 设计区域外框 === */
    toolBox->addItem(m1, QStringLiteral("乘波体设计"));
    toolBox->addItem(m2, QStringLiteral("流线追踪"));
    toolBox->addItem(m3, QStringLiteral("圆锥流场计算"));
    toolBox->addItem(m4, QStringLiteral("气动分析"));
    //toolBox->addItem(m5, QStringLiteral("输出设置"));
    //toolBox->setFixedWidth(600);

    /* 按钮区 */
    QHBoxLayout* hbl = new QHBoxLayout();
    hbl->setAlignment(Qt::AlignLeft);
    QPushButton* designBtn = new QPushButton(QStringLiteral("设计"));
    QPushButton* analBtn = new QPushButton(QStringLiteral("分析"));
    QPushButton* expBtn = new QPushButton(QStringLiteral("导出"));
    QPushButton* saveBtn = new QPushButton(QStringLiteral("保存"));
    QPushButton* loadBtn = new QPushButton(QStringLiteral("加载"));
    hbl->addWidget(designBtn);
    hbl->addWidget(analBtn);
    hbl->addWidget(expBtn);
    hbl->addWidget(saveBtn);
    hbl->addWidget(loadBtn);

    ////QVBoxLayout* vbl = new QVBoxLayout(internalWidget);
    //QVBoxLayout* vbl = new QVBoxLayout(this);
    ////vbl->addWidget(tab);
    //vbl->addWidget(toolBox);
    //vbl->addLayout(hbl);
    ////vbl->addWidget(outputLog);
    //vbl->addWidget(outputBox);

    /* 1. 外框：左上角标题“设计” */
    QGroupBox* designBox = new QGroupBox(QStringLiteral("设计"));
    QVBoxLayout* designLay = new QVBoxLayout(designBox);
    //designBox->setLayout(designLay);
    designLay->addWidget(toolBox);   // 5 个抽屉完全保留

    /* 2. 主布局：外框 + 按钮区 + 输出区 */
    QVBoxLayout* vbl = new QVBoxLayout(this);
    vbl->addWidget(designBox);   // 被“设计”外框包围的抽屉
    //vbl->addLayout(hbl);         // 按钮区独立
    vbl->addWidget(outputBox);   // 输出区独立

    /* 4. 信号槽连接 */
    connect(designBtn, &QPushButton::clicked, this, &DesignAnalysisDialog::onDesign);
    connect(analBtn, &QPushButton::clicked, this, &DesignAnalysisDialog::onAnalysis);
    connect(expBtn, &QPushButton::clicked, this, &DesignAnalysisDialog::onExportGeometry);
    connect(saveBtn, &QPushButton::clicked, this, &DesignAnalysisDialog::onSaveXml);
    connect(loadBtn, &QPushButton::clicked, this, &DesignAnalysisDialog::onLoadXml);

    /* 5. 设定初始大小（可选） */
    // resize(800, 480);

}

DesignAnalysisDialog::~DesignAnalysisDialog()
{
}

QString DesignAnalysisDialog::timeStamp() const
{
    return QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss");
}

//void DesignAnalysisDialog::log(const QString& s)
//{
//    QStringList lines = s.split('\n', QString::SkipEmptyParts);
//    for (const QString& line : lines)
//        outputLog->append(QString("[%1] %2").arg(timeStamp(), line));
//}

void DesignAnalysisDialog::log(const QString& s) {
    outputLog->append(QString("[%1] %2").arg(timeStamp(), s));
}


void DesignAnalysisDialog::onDesign()
{
    if (proc->state() == QProcess::Running) return;

    if (caseDir().isEmpty()) {
        log(QStringLiteral("⚠️ 设计失败：请先指定算例目录"));
        return;
    }

    startBusy();
    QTimer::singleShot(60000, this, [this]() {  // 1 分钟
        if (proc->state() == QProcess::Running) {
            log("⚠️ 操作超时，强制终止");
            proc->terminate();
            if (!proc->waitForFinished(5000)) proc->kill();
            stopBusy();
        }
        });

    //ensureCaseDir();            // 1. 目录 & xml 就绪

    //if (caseDir().isEmpty())    // 用户可能取消
    //    return;

    // 直接写入当前参数到 current_case.xml
    QString xmlPath = QDir(caseDir()).filePath("current_case.xml");
    if (!writeExampleXml(xmlPath)) {
        log(QStringLiteral("⚠️ 设计失败：写入当前算例 xml 失败"));
        return;
    }


    /* 2. 以下每次都要做：写输入 / 拷基准 / 运行 */
    runDesignPhase();           // 就是前面抽出来的函数
}


//void DesignAnalysisDialog::onAnalysis()
//{
//    if (caseDir().isEmpty()) {
//        log(QStringLiteral("⚠️ 分析失败：请先指定算例目录"));
//        return; 
//    }
//    if (!m_isDesignDone) {
//        log("⚠️ 分析失败：请先完成设计！");
//        return;
//    }
//    if (proc->state() == QProcess::Running) return;
//
//    startBusy();
//    QTimer::singleShot(60000, this, [this]() {  // 1 分钟
//        if (proc->state() == QProcess::Running) {
//            log("⚠️ 操作超时，强制终止");
//            proc->terminate();
//            if (!proc->waitForFinished(5000)) proc->kill();
//            stopBusy();
//        }
//        });
//    log(QStringLiteral("开始分析..."));
//    QString exe = QDir::current().filePath("habp.exe");
//    if (!QFile::exists(exe)) { log(QStringLiteral("⚠️ 找不到 habp.exe")); return; }
//
//    proc->start(exe, { ".wr", ".wr", "." }, QIODevice::ReadOnly);
//    proc->disconnect(SIGNAL(finished(int, QProcess::ExitStatus)));
//    /*connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
//        this, [this](int code) {
//            if (code == 0) {
//                QFile f(QDir(caseDir()).filePath(".wr/clcd.dat"));
//                if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
//                    log("clcd.dat:\n" + f.readAll());
//                    log("✅ 分析完成");
//                }
//            }
//            else {
//                log("⚠️ 分析失败！");
//            }
//        });*/
//    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
//        this, [this](int code) {
//            stopBusy();
//            if (code != 0) {
//                log("⚠️ 分析失败！");
//                return;
//            }
//            QFile f(QDir(caseDir()).filePath(".wr/clcd.dat"));
//            if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
//                log("⚠️ 找不到 clcd.dat");
//                return;
//            }
//            QTextStream in(&f);
//            QString line = in.readLine();          // 变量行
//            QString data = in.readLine();          // 数值行
//            f.close();
//
//            /* 去掉逗号再切分 */
//            QStringList vars = line.replace(",", " ").simplified().split(' ');
//            QStringList vals = data.simplified().split(' ');
//
//            /* 去掉行首 "variables = " 残留 */
//            if (!vars.isEmpty() && vars.first() == "variables") vars.removeFirst();
//            if (!vars.isEmpty() && vars.first() == "=")        vars.removeFirst();
//
//            QStringList out;
//            out << "clcd.dat:";
//            out << "气动分析数据：";
//            for (int i = 0; i < vars.size() && i < vals.size(); ++i)
//                out << QString("%1 = %2").arg(vars[i], vals[i]);
//            log(out.join("\n"));
//        });
//
//}


void DesignAnalysisDialog::onAnalysis()
{
    if (caseDir().isEmpty()) {
        log(QStringLiteral("⚠️ 分析失败：请先指定算例目录"));
        return;
    }
    if (!m_isDesignDone) {
        log(QStringLiteral("⚠️ 分析失败：请先完成设计！"));
        return;
    }
    if (proc->state() == QProcess::Running) return;

    startBusy();
    QTimer::singleShot(60000, this, [this]() {  // 1 分钟
        if (proc->state() == QProcess::Running) {
            log("⚠️ 操作超时，强制终止");
            proc->terminate();
            if (!proc->waitForFinished(5000)) proc->kill();
            stopBusy();
        }
        });

    log(QStringLiteral("开始分析..."));

    // 获取马赫数、来流静压、来流静温属性的值
    double mach = machEdit->text().toDouble();
    double pressure = pEdit->text().toDouble();
    double temperature = tEdit->text().toDouble();
    QString viscousOption = viscousCombo->currentText();

    // 更新 aero_input 文件
    QString aeroInputPath = QDir(caseDir()).filePath(".wr/aero_input");
    QString installDir = QDir::currentPath();
    QString originalAeroInputPath = installDir + "/aero_input";

    QFile originalAeroInput(originalAeroInputPath);
    if (!originalAeroInput.exists()) {
        log("找不到原始 aero_input 文件");
        stopBusy();
        return;
    }

    // 先复制原始 aero_input 文件到目标目录
    if (QFile::exists(aeroInputPath)) {
        QFile::remove(aeroInputPath);
        log("已删除现有的 aero_input 文件");
    }

    if (!QFile::copy(originalAeroInputPath, aeroInputPath)) {
        log("复制 aero_input 文件失败");
        stopBusy();
        return;
    }
    log("aero_input 文件已成功复制到算例目录");

    QFile aeroInputFile(aeroInputPath);
    if (!aeroInputFile.open(QIODevice::ReadWrite | QIODevice::Text)) {
        log("更新 aero_input 文件时出错");
        stopBusy();
        return;
    }


    QTextStream aeroStream(&aeroInputFile);
    QString line;
    while (!aeroStream.atEnd()) {
        line = aeroStream.readLine();
        if (line.contains("machfs")) {
            line.replace("machfs = 5.0", QString("machfs = %1").arg(mach));
        }
        else if (line.contains("pfs")) {
            line.replace("pfs = 100000", QString("pfs = %1").arg(pressure));
        }
        else if (line.contains("tfs")) {
            line.replace("tfs = 300", QString("tfs = %1").arg(temperature));
        }
        else if (line.contains("ismth")) {
            if (viscousOption == "无粘") {
                line.replace("ismth = 3", "ismth = 0");
            }
            else {
                line.replace("ismth = 0", "ismth = 3");
            }
        }
        aeroStream << line << "\n";
    }

    aeroInputFile.close();
    log("aero_input 文件已成功更新");



    // 复制 geom_input 文件到 .wr/ 目录
    QString geomInputPath = installDir + "/geom_input";
    QString destinationPath = QDir(caseDir()).filePath(".wr/geom_input");

    if (QFile::exists(destinationPath)) {
        QFile::remove(destinationPath);
        log("已删除现有的 geom_input 文件");
    }

    if (!QFile::copy(geomInputPath, destinationPath)) {
        log("复制 geom_input 文件失败");
        stopBusy();
        return;
    }
    log("geom_input 文件已成功复制到算例目录");

    // 运行 habp.exe 文件
    QString exe = installDir + "/habp.exe";
    if (!QFile::exists(exe)) {
        log("找不到 habp.exe");
        stopBusy();
        return;
    }

    proc->setWorkingDirectory(caseDir());
    proc->start(exe, { ".wr", ".wr", "." }, QIODevice::ReadOnly);
    proc->disconnect(SIGNAL(finished(int, QProcess::ExitStatus)));
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int code) {
            stopBusy();
            if (code != 0) {
                log("⚠️ 分析失败！");
                return;
            }
            QFile f(QDir(caseDir()).filePath(".wr/clcd.dat"));
            if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
                log("⚠️ 找不到 clcd.dat");
                return;
            }
            QTextStream in(&f);
            QString line = in.readLine();          // 变量行
            QString data = in.readLine();          // 数值行
            f.close();

            QStringList vars = line.replace(",", " ").simplified().split(' ');
            QStringList vals = data.simplified().split(' ');

            if (!vars.isEmpty() && vars.first() == "variables") vars.removeFirst();
            if (!vars.isEmpty() && vars.first() == "=")        vars.removeFirst();

            QStringList out;
            out << "clcd.dat:";
            out << "气动分析数据：";
            for (int i = 0; i < vars.size() && i < vals.size(); ++i)
                out << QString("%1 = %2").arg(vars[i], vals[i]);
            log(out.join("\n"));
        });
}



void DesignAnalysisDialog::onExportGeometry()
{
    if (caseDir().isEmpty()) {
        log(QStringLiteral("⚠️ 导出失败：请先指定算例目录"));
        return;
    }
    if (!m_isDesignDone) {
        log("⚠️ 导出失败：请先完成设计！");
        return;
    }
    if (proc->state() == QProcess::Running) return;

    int nStr = streamlineCountEdit->text().toInt();
    int nFlow = 100;
    int type = exportCombo->currentIndex() + 1;
    QString exe = QDir::current().filePath("exportIGES/tranTecpToIGES.exe");
    if (!QFile::exists(exe)) { log(QStringLiteral("⚠️ 导出失败：找不到 tranTecpToIGES.exe")); return; }

    proc->start(exe, { QString::number(nStr), QString::number(nFlow), QString::number(type) });
    proc->disconnect(SIGNAL(finished(int, QProcess::ExitStatus)));
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int code) {
            log(code == 0 ? QStringLiteral("✅ 导出完成")
                : QStringLiteral("⚠️ 导出失败！"));
        });
}

void DesignAnalysisDialog::onSaveXml()
{
    QString file = QFileDialog::getSaveFileName(this, QStringLiteral("保存xml"), "", "*.xml");
    if (file.isEmpty()) return;
    QFile f(file);
    f.open(QIODevice::WriteOnly);
    QXmlStreamWriter w(&f);
    w.writeStartDocument();
    w.writeStartElement("root");
    w.writeTextElement("mach", machEdit->text());
    w.writeTextElement("shockAngle", shockAngleEdit->text());
    w.writeEndElement();
    f.close();
    log(QStringLiteral("✅ 保存成功：xml 已保存"));
}

void DesignAnalysisDialog::onLoadXml()
{
    QString file = QFileDialog::getOpenFileName(this, QStringLiteral("加载算例"), "", "*.xml");
    if (file.isEmpty()) return;

    QFileInfo fi(file);
    setCaseDir(fi.absolutePath());

    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        log(QStringLiteral("⚠️ 加载失败：无法打开 XML"));
        return;
    }

    QXmlStreamReader r(&f);
    auto nextVal = [&](QString& out) {
        while (!r.atEnd()) {
            if (r.readNext() == QXmlStreamReader::StartElement &&
                !r.name().toString().endsWith("_value") &&
                !r.name().toString().contains("option"))
                continue;
            out = r.readElementText();
            return true;
        }
        return false;
        };

    QString buf;
    while (!r.atEnd()) {
        if (r.readNext() != QXmlStreamReader::StartElement) continue;
        QString n = r.name().toString();

        /* 模块1 */
        if (n == "type_value") { typeCombo->setCurrentText(r.readElementText()); }
        else if (n == "mach_value") { machEdit->setText(r.readElementText()); }
        else if (n == "shock_angle_value") { shockAngleEdit->setText(r.readElementText()); }
        else if (n == "length_value") { lengthEdit->setText(r.readElementText()); }

        /* 模块2 */
        else if (n == "time_step_value") { timeStepEdit->setText(r.readElementText()); }
        else if (n == "streamline_count_value") { streamlineCountEdit->setText(r.readElementText()); }
        else if (n == "non_dim_length_value") { nonDimLengthEdit->setText(r.readElementText()); }
        else if (n == "length_tolerance_value") { lengthTolEdit->setText(r.readElementText()); }

        /* 模块3 */
        else if (n == "calc_option_var") {
            int id = r.readElementText().toInt();
            calcGroup->button(id)->setChecked(true);
        }
        else if (n == "angle_tolerance_value") { angleTolEdit->setText(r.readElementText()); }
        else if (n == "step_value") { stepEdit->setText(r.readElementText()); }

        /* 模块4 */
        else if (n == "viscous_option_var") { viscousCombo->setCurrentText(r.readElementText()); }
        else if (n == "flow_value") { flowEdit->setText(r.readElementText()); }
        else if (n == "come_flow_pressure_value") { pEdit->setText(r.readElementText()); }
        else if (n == "come_flow_temperature_value") { tEdit->setText(r.readElementText()); }

        /* 模块5 */
        else if (n == "file_type_value") { fileTypeCombo->setCurrentText(r.readElementText()); }

        /* 模块6 */
        else if (n == "back_angle_value") { backAngleEdit->setText(r.readElementText()); }
        else if (n == "curve_ratio_value") { curveRatioEdit->setText(r.readElementText()); }

        /* 模块7 - 输出日志 */
        else if (n == "output_content") {
            QString txt = r.readElementText();
            outputLog->clear();
            outputLog->setPlainText(txt);   // 还原上一次运行记录
        }
    }

    f.close();
    log(QStringLiteral("✅ 加载成功：算例已加载：") + file);
    log(QStringLiteral("算例目录已设置为：") + caseDir());
}


QStringList DesignAnalysisDialog::currentParamXml() const
{
    QStringList out;
    out << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>";
    out << "<settings>";
    /* 模块1 */
    out << QString(R"(  <module name="wave_rider_design">)");
    out << QString(R"(    <type_value>%1</type_value>)").arg(typeCombo->currentText());
    out << QString(R"(    <mach_value>%1</mach_value>)").arg(machEdit->text());
    out << QString(R"(    <shock_angle_value>%1</shock_angle_value>)").arg(shockAngleEdit->text());
    out << QString(R"(    <length_value>%1</length_value>)").arg(lengthEdit->text());
    out << QString(R"(  </module>)");
    /* 模块2 */
    out << QString(R"(  <module name="2">)");
    out << QString(R"(    <time_step_value>%1</time_step_value>)").arg(timeStepEdit->text());
    out << QString(R"(    <streamline_count_value>%1</streamline_count_value>)").arg(streamlineCountEdit->text());
    out << QString(R"(    <non_dim_length_value>%1</non_dim_length_value>)").arg(nonDimLengthEdit->text());
    out << QString(R"(    <length_tolerance_value>%1</length_tolerance_value>)").arg(lengthTolEdit->text());
    out << QString(R"(  </module>)");
    /* 模块3 */
    out << QString(R"(  <module name="3">)");
    out << QString(R"(    <calc_option_var>%1</calc_option_var>)").arg(calcGroup->checkedId());
    out << QString(R"(    <angle_tolerance_value>%1</angle_tolerance_value>)").arg(angleTolEdit->text());
    out << QString(R"(    <step_value>%1</step_value>)").arg(stepEdit->text());
    out << QString(R"(  </module>)");
    /* 模块4 */
    out << QString(R"(  <module name="4">)");
    out << QString(R"(    <viscous_option_var>%1</viscous_option_var>)").arg(viscousCombo->currentText());
    out << QString(R"(    <flow_value>%1</flow_value>)").arg(flowEdit->text());
    out << QString(R"(    <come_flow_pressure_value>%1</come_flow_pressure_value>)").arg(pEdit->text());
    out << QString(R"(    <come_flow_temperature_value>%1</come_flow_temperature_value>)").arg(tEdit->text());
    out << QString(R"(  </module>)");
    /* 模块5 */
    out << QString(R"(  <module name="5">)");
    out << QString(R"(    <file_type_value>%1</file_type_value>)").arg(fileTypeCombo->currentText());
    out << QString(R"(    <output_content>%1</output_content>)").arg(outputLog->toPlainText().toHtmlEscaped());
    out << QString(R"(  </module>)");
    /* 模块6 */
    out << QString(R"(  <module name="6">)");
    out << QString(R"(    <back_angle_value>%1</back_angle_value>)").arg(
        wideSpeedGroup->isVisible() ? backAngleEdit1->text() : backAngleEdit->text());
    out << QString(R"(    <curve_ratio_value>%1</curve_ratio_value>)").arg(
        wideSpeedGroup->isVisible() ? curveRatioEdit1->text() : curveRatioEdit->text());
    out << QString(R"(  </module>)");
    out << "</settings>";
    return out;
}

bool DesignAnalysisDialog::writeExampleXml(const QString& xmlPath)
{
    QFile f(xmlPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream ts(&f);
    for (const QString& line : currentParamXml()) ts << line << "\n";
    f.close();
    return true;
}


void DesignAnalysisDialog::ensureCaseDir()
{
    if (caseDir().isEmpty())        // 还没指定过目录
    {
        QString xmlPath = QFileDialog::getSaveFileName(
            this, "新建算例", "new_case.xml", "XML files (*.xml)");
        if (xmlPath.isEmpty()) return;          // 用户取消
        if (!writeExampleXml(xmlPath))
        {
            log("⚠️ 写入 xml 失败"); return;
        }
        QFileInfo fi(xmlPath);
        setCaseDir(fi.absolutePath());          // 设置新目录
    }
    else                            // 已有目录，直接覆盖写当前参数
    {
        QString xmlPath = QDir(caseDir()).filePath("current_case.xml");
        if (!writeExampleXml(xmlPath))
        {
            log("⚠️ 写入 xml 失败"); return;
        }
    }

    // 每次都要创建 .wr
    QDir wrDir(caseDir() + "/.wr");
    if (!wrDir.exists())
        QDir(caseDir()).mkdir(".wr");
}

void DesignAnalysisDialog::runDesignPhase()
{
    //// 若基准流场已存在且参数不符，强制用“读取”模式
    //if (QFile::exists(QDir(caseDir()).filePath(baseDatFileName()))){
    //    // 这里可以再加 Mach/角度一致性判断
    //    calcGroup->button(0)->setChecked(true);   // 读取
    //    log("基准流场已存在，自动切换为‘读取’模式，避免重复计算");
    //}
    //else {

    //}
    
    /* 5.1 写 strmLin_input（下表面） */
    // ---------- 1. 拿到三件套 ----------
    WaveRiderMeta m = currentMeta();


    // ---------- 2. 若用户选了“计算”但基准已存在且参数不符→强制降级 ----------
    bool wantCalc = (calcGroup->checkedId() == 1);
    if (wantCalc)
    {
        QString datPath = QDir(caseDir()).filePath(m.baseDat);
        if (QFile::exists(datPath))
        {
            int ret = QMessageBox::question(this,
                QStringLiteral("基准流场已存在"),
                QStringLiteral("当前目录已存在 %1，继续“计算”会覆盖。\n"
                    "建议直接“读取”模式，是否自动切换？").arg(m.baseDat),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::Yes);
            // 用户关闭窗口立即回到自由态并关掉进度条
            if (ret != QMessageBox::Yes && ret != QMessageBox::No)
            {
                stopBusy();
                return;
            }
            if (ret == QMessageBox::Yes)
            {
                calcGroup->button(0)->setChecked(true); // 改为读取
                wantCalc = false;
            }
        }
    }


    log("开始设计，请等待...");

    // ---------- 3. 写文件 ----------
    QFile fstrm(QDir(caseDir()).filePath("strmLin_input"));
    if (!fstrm.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        log("⚠️ 写 strmLin_input 失败"); return;
    }

    QTextStream s(&fstrm);
    s << "&strmLinSet\n"
        << "dt = " << timeStepEdit->text() << "\n"
        // dt：浮点型，时间积分步长，默认值 0.01
        << "n_strmLin = " << streamlineCountEdit->text() << "\n"
        // n_strmLin：整型，乘波体半模流线数量，影响几何表示精度
        << "xchord = " << nonDimLengthEdit->text() << "\n"
        // xchord：浮点型，乘波体特征长度（估计值），计算相对几何误差时的分母，默认值 1.0；
        << "eps_x = " << lengthTolEdit->text().replace("e", "D", Qt::CaseInsensitive) << "\n"
        // eps_x：浮点型，几何容差，默认值为 1.0D-6
        << "intpvel = 0\n/\n\n"; 
        //intpvel：决定流场变量是在程序内部计算，还是由外部读入流场再进行插值，默认值 0；
        //• intpvel = 0，内部计算，包括二维切楔流场，三维圆锥流场（轴对称二维）和自由来流流场；
        //• intpvel = 1，外部读入，包括特征线法计算的轴对称流场。

    /*s << "&wave\n"
        << "itype = " << (typeCombo->currentIndex() == 0 ? 3 :
            typeCombo->currentIndex() == 1 ? 2 :
            typeCombo->currentIndex() == 2 ? 4 : 8) << "\n"
        << "ifct = " << (typeCombo->currentIndex() + 1) << "\n"
        << "mach = " << machEdit->text() << "\n"
        << "shk_theta = " << shockAngleEdit->text() << "\n"
        << "alpha = 0.0\n"
        << "lch = " << lengthEdit->text() << "\n/\n\n";*/

    s << "&wave\n"
        << "itype = " << m.itype << "\n" 
        // itype：整型，生成表面的类型；
        // itype=1，各种类型的上表面；
        // itype=3，锥型下表面；
        // itype=8，基于密切锥的曲线头部可控后掠角乘波体，与 ifct=5 配合使用；
        << "ifct = " << m.ifct << "\n"
        // ifct：整型，生成一个面时对应的前缘曲线怎么计算，主要是针对上表面；
        << "mach = " << machEdit->text() << "\n"
        // mach：浮点型，马赫数
        << "shk_theta = " << shockAngleEdit->text() << "\n"
        << "n_strmLin_wedge = 0" << "\n"
        << "alpha = 0.0\n"
        << "lch = " << lengthEdit->text() << "\n/\n\n";
    s << "&tayM\n"
        //<< "itm = " << calcGroup->checkedId() << "\n"
        << "itm   = " << (wantCalc ? 1 : 0) << "\n"   
        // itm：整型，定义锥型流场是否需要重新计算；
        // 0=读取 1=计算
        << "tmeps = " << angleTolEdit->text().replace("e", "D", Qt::CaseInsensitive) << "\n"
        // tmeps：浮点型，收敛判定，默认值 1.0D-4；
        << "tmdh = " << stepEdit->text().replace("e", "D", Qt::CaseInsensitive) << "\n/\n\n";
        // tmdh：浮点型，推进步长，默认值-5.0D-5；
    s << "&surfG\n"
        << "il = " << flowEdit->text() << "\n"
        << "idis = 0\n/\n\n";
    s << "&charline\n"
        << "npt = 100\n/\n\n";
    s << "&sweep\n"
        << "npart = 5\n"
        << "nstrcur = 10\n/\n\n";
    fstrm.close();

    /* 5.2 单后掠 / 双后掠 → swpicc_input */
    if (typeCombo->currentIndex() >= 3)
    {
        QFile fsw(QDir(caseDir()).filePath("swpicc_input"));
        if (!fsw.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            log("⚠️ 写 swpicc_input 失败"); return;
        }
        QTextStream ss(&fsw);
        ss << "&icc\n";
        int nStr = streamlineCountEdit->text().toInt() / 2;
        ss << "npart = 5\n";
        ss << "np = " << nStr << ", " << (streamlineCountEdit->text().toInt() - nStr) << "\n";
        ss << "lam1 = " << (wideSpeedGroup->isVisible() ? backAngleEdit1->text() : backAngleEdit->text()) << "\n";
        ss << "lam2 = 0.0\n";
        ss << "beta = " << shockAngleEdit->text() << "\n";
        ss << "la = " << lengthEdit->text() << "\n";
        ss << "ltot = 4.0\n";
        ss << "lr1 = 0.9\n";
        ss << "lr2 = 0.5\n";
        ss << "lr5 = 0.3\n";
        ss << "rft = 0.5\n";
        ss << "z0 = -5.0\n";
        ss << "x0 = " << QString::number(-2.0 * lengthEdit->text().toDouble()) << "\n";
        ss << "dr_ratio = " << (wideSpeedGroup->isVisible() ? curveRatioEdit1->text() : curveRatioEdit->text()) << "\n";
        ss << "/\n\n";
        ss << "&centpart\n";
        ss << "lcent = 0.0\n";
        ss << "ncent = 0\n/\n";
        fsw.close();
    }

    /* 5.3 单后掠 + 计算模式 → 先调用 genIccfctcenter.exe 生成基准流场 */
    if (typeCombo->currentIndex() == 3 && wantCalc)
    {
        QString iccExe = QDir::current().filePath("genIccfctcenter.exe");
        if (!QFile::exists(iccExe))
        {
            log("⚠️ 找不到 genIccfctcenter.exe");
            return;
        }

        double lp0 = curveRatioEdit1->text().toDouble();
        double lp1 = 1.0 - lp0;

        QStringList args = {
            "--Ma", machEdit->text(),
            "--la", lengthEdit->text(),
            "--lp0", curveRatioEdit1->text(),   // 曲线头部比例
            "--lp1", QString::number(lp1),      // 第一后掠比例
            "--lam1", backAngleEdit1->text(),
            "--lam2", QString::number(1),//backAngle2Edit2->text(),
            "--beta", shockAngleEdit->text(),
            "--npt", QString::number(streamlineCountEdit->text().toInt() / 3), // 每段点数
            "--out", QDir(caseDir()).filePath("iccfctcenter.dat")
        };

        proc->setWorkingDirectory(caseDir());
        //proc->start(iccExe, args, QIODevice::ReadOnly);
        //if (!proc->waitForFinished(-1))
        //{
        //    log("⚠️ genIccfctcenter.exe 运行失败/超时");
        //    return;
        //}

        // 先断开旧连接，避免信号叠加
        disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);

        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int code, QProcess::ExitStatus) {
                if (code != 0) { log("⚠️ genIccfctcenter 失败"); return; }
                log("✅ iccfctcenter.dat 已生成（单后掠计算模式）");
                // 直接继续后续：拷贝基准 → 写输入 → 启动设计
                continueAfterIccDatReady();
            });

        proc->start(iccExe, args, QIODevice::ReadOnly);
        return;  // 必须 return，防止下面代码被同步执行

        //QString iccOut = proc->readAllStandardOutput();
        //QString iccErr = proc->readAllStandardError();
        //if (!iccErr.isEmpty()) log("genIccfctcenter stderr:\n" + iccErr);
        //if (!iccOut.isEmpty()) log("genIccfctcenter stdout:\n" + iccOut);

        //log("✅ iccfctcenter.dat 已生成（单后掠计算模式）");
    }

    /* 5.4 双后掠 + 计算模式 → 先调用 genIccfctcenter.exe 生成基准流场 */
    if (typeCombo->currentIndex() == 4 && wantCalc)
    {
        QString iccExe = QDir::current().filePath("genIccfctcenter.exe");
        if (!QFile::exists(iccExe))
        {
            log("⚠️ 找不到 genIccfctcenter.exe");
            return;
        }

        QStringList args = {
            "--Ma", machEdit->text(),
            "--la", lengthEdit->text(),
            "--lp0", curveRatioEdit2->text(),          // 曲线头部比例
            "--lp1", firstSweepRatioEdit->text(),      // 第一后掠比例
            "--lam1", backAngle1Edit2->text(),
            "--lam2", backAngle2Edit2->text(),
            "--beta", shockAngleEdit->text(),
            "--npt", QString::number(streamlineCountEdit->text().toInt() / 3), // 每段点数
            "--out", QDir(caseDir()).filePath("iccfctcenter.dat")
        };

        proc->setWorkingDirectory(caseDir());
        /*proc->start(iccExe, args, QIODevice::ReadOnly);
        if (!proc->waitForFinished(-1))
        {
            log("⚠️ genIccfctcenter.exe 运行失败/超时");
            return;
        }*/

        disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);

        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int code, QProcess::ExitStatus) {
                if (code != 0) { log("⚠️ genIccfctcenter 失败"); return; }
                log("✅ iccfctcenter.dat 已生成（双后掠计算模式）");
                continueAfterIccDatReady();
            });

        proc->start(iccExe, args, QIODevice::ReadOnly);
        return;


        //QString iccOut = proc->readAllStandardOutput();
        //QString iccErr = proc->readAllStandardError();
        //if (!iccErr.isEmpty()) log("genIccfctcenter stderr:\n" + iccErr);
        //if (!iccOut.isEmpty()) log("genIccfctcenter stdout:\n" + iccOut);

        //log("✅ iccfctcenter.dat 已生成（双后掠计算模式）");

    }



    QString baseDat = currentMeta().baseDat;
    QString dst = QDir(caseDir()).filePath(baseDat);

    // 如果是“单后掠角”或“双后掠角”且用户选择“计算”，跳过文件选择
    bool isSingleSweep = (typeCombo->currentIndex() == 3);
    bool isDoubleSweep = (typeCombo->currentIndex() == 4);

    if ((isSingleSweep || isDoubleSweep) && wantCalc) {
        log("计算模式：跳过基准流场选择，由计算生成");
    }
    else {
        // 其他情况仍需用户选择
        QString filter = QString("基准流场文件 (%1);;所有文件 (*)").arg(baseDat);
        QString src = QFileDialog::getOpenFileName(
            this,
            QStringLiteral("请选择基准流场文件（%1）").arg(baseDat),
            QDir::currentPath(),
            filter);
        if (src.isEmpty()) {
            stopBusy();
            log("基准流场选择被取消，设计终止。");
            return;
        }

        if (QFile::exists(dst) && !QFile::remove(dst)) {
            log("⚠️ 目标文件无法删除，可能是被占用或无权限");
            return;
        }

        if (!QFile::copy(src, dst)) {
            log("⚠️ 基准流场拷贝失败！");
            return;
        }
        log("基准流场拷贝成功：" + src + " → " + dst);
    }


    /* 5.5  单/双后掠需要跑两次 genWaveRider：下表面 + 上表面 */
    if (typeCombo->currentIndex() >= 3)
    {

        ///* 下表面：itype=8 */
        //writeStrmLinInputAndRun(8, 5);

        ///* 上表面：itype=1 */
        //writeStrmLinInputAndRun(1, 5);

        //if (typeCombo->currentIndex() == 4) {
        //    /* 对 lower.dat 做后处理（双后掠 lower 需要二次插值） */
        //    QString procExe = QDir::current().filePath("lowerProcessor.exe");
        //    int nStr = streamlineCountEdit->text().toInt();
        //    int nFlow = flowEdit->text().toInt();
        //    QProcess lowProc;
        //    lowProc.setWorkingDirectory(caseDir());
        //    lowProc.start(procExe, { QString::number(nStr), QString::number(nFlow) });
        //    if (!lowProc.waitForFinished(-1)) {
        //        log("⚠️ lowerProcessor.exe 运行失败"); return;
        //    }
        //    log("✅ lower.dat 后处理完成");
        //}
        //
        //m_isDesignDone = true;
        //emit designFinished();

        startBusy();  // 进度条开始转

        int nStr = streamlineCountEdit->text().toInt();
        int nFlow = flowEdit->text().toInt();

        // 第一步：下表面
        disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, nStr, nFlow](int code, QProcess::ExitStatus) {
                if (code != 0) {
                    stopBusy();
                    log("⚠️ 下表面设计失败");
                    return;
                }
                log("✅ 下表面完成 → 开始上表面");

                // 第二步：上表面
                disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
                connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, nStr, nFlow](int code2, QProcess::ExitStatus) {
                        if (code2 != 0) {
                            stopBusy();
                            log("⚠️ 上表面设计失败");
                            return;
                        }
                        log("✅ 上表面完成");

                        // 第三步：双后掠专属后处理
                        if (typeCombo->currentIndex() == 4) {
                            QString procExe = QDir::current().filePath("lowerProcessor.exe");
                            QProcess* lowProc = new QProcess(this);
                            lowProc->setWorkingDirectory(caseDir());
                            connect(lowProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                                this, [this, lowProc](int c3) {
                                    lowProc->deleteLater();
                                    stopBusy();
                                    if (c3 == 0) {
                                        log("✅ lower.dat 后处理完成");
                                        m_isDesignDone = true;
                                        emit designFinished();
                                        if (m_autoAnalysis) {
                                            m_autoAnalysis = false;
                                            onAnalysis();
                                        }
                                    }
                                    else {
                                        log("⚠️ lowerProcessor 失败");
                                    }
                                });
                            lowProc->start(procExe, { QString::number(nStr), QString::number(nFlow) });
                        }
                        else {
                            // 单后掠直接结束
                            stopBusy();
                            m_isDesignDone = true;
                            emit designFinished();
                            if (m_autoAnalysis) {
                                m_autoAnalysis = false;
                                onAnalysis();
                            }
                        }
                    });
                writeStrmLinInputAndRun(1, 5);  // 上表面
            });

        // 点火：下表面
        writeStrmLinInputAndRun(8, 5);

    }
    
    if (typeCombo->currentIndex() == 0)
    {
        /* 锥导类型：先跑下表面 → 再跑上表面 → 读图 */
        startBusy();

        int nStr = streamlineCountEdit->text().toInt();
        int nFlow = flowEdit->text().toInt();

        // 下表面
        disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, nStr, nFlow](int code, QProcess::ExitStatus) {
                if (code != 0) { stopBusy(); log("⚠️ 下表面设计失败"); return; }
                log("✅ 下表面完成 → 开始上表面");

                // 上表面
                disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
                connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, nStr, nFlow](int code2, QProcess::ExitStatus) {
                        stopBusy();
                        if (code2 != 0) {
                            log("⚠️ 上表面设计失败");
                            return;
                        }
                        log("✅ 上表面完成，设计链结束");

                        m_isDesignDone = true;
                        emit designFinished();
                        if (m_autoAnalysis) {
                            m_autoAnalysis = false;
                            onAnalysis();
                        }
                    });
                writeStrmLinInputAndRun(1, 2);   // 上表面：itype=1, ifct=2
            });

        // 点火：下表面
        writeStrmLinInputAndRun(2, 2);   // 下表面：锥导 2 2 / 楔导 2 1 / 密切锥 4 1
    }

    if (typeCombo->currentIndex() == 1)
    {
        /* 楔导类型：先跑下表面 → 再跑上表面 → 读图 */
        startBusy();

        int nStr = streamlineCountEdit->text().toInt();
        int nFlow = flowEdit->text().toInt();

        // 下表面
        disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this, nStr, nFlow](int code, QProcess::ExitStatus) {
                if (code != 0) { stopBusy(); log("⚠️ 下表面设计失败"); return; }
                log("✅ 下表面完成 → 开始上表面");

                // 上表面
                disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
                connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                    this, [this, nStr, nFlow](int code2, QProcess::ExitStatus) {
                        stopBusy();
                        if (code2 != 0) {
                            log("⚠️ 上表面设计失败");
                            return;
                        }
                        log("✅ 上表面完成，设计链结束");

                        m_isDesignDone = true;
                        emit designFinished();
                        if (m_autoAnalysis) {
                            m_autoAnalysis = false;
                            onAnalysis();
                        }
                    });
                writeStrmLinInputAndRun(1, 1);   // 上表面：itype=1, ifct=2
            });

        // 点火：下表面
        writeStrmLinInputAndRun(2, 1);   // 下表面：锥导 2 2 / 楔导 2 1 / 密切锥 4 1
    }
    else
    {
        ///* 非后掠类型，只跑一次（默认下表面） */
        //writeStrmLinInputAndRun(m.itype, m.ifct);
        //
        //m_isDesignDone = true;
        //qDebug() << "[DEBUG] emit designFinished() 即将触发";
        ////log(QString("✅"));
        //emit designFinished();

        /* 非后掠类型，只跑一次（默认下表面）—— 异步 */
        startBusy();  // ← 进度条开始转

        // 断开旧连接，避免多次触发
        disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);

        connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus) {
                stopBusy();  // ← 进度条停

                log(QString("设计进程结束：exitCode=%1").arg(exitCode));
                log(proc->readAllStandardOutput());
                log(proc->readAllStandardError());

                if (exitCode == 0) {
                    m_isDesignDone = true;
                    emit designFinished();
                    log("✅ 设计成功");

                    if (m_autoAnalysis) {
                        m_autoAnalysis = false;
                        onAnalysis();  // 自动分析
                    }
                }
                else {
                    log("⚠️ 设计失败，退出码非 0");
                }
            }, Qt::UniqueConnection);

        writeStrmLinInputAndRun(m.itype, m.ifct);
    }


    if (m_autoAnalysis) {
        m_autoAnalysis = false;
        onAnalysis();                   // 设计结束→自动分析
    }


    QTimer::singleShot(3000, this, [this]() { // 3秒超时
        if (proc->state() == QProcess::Running) {
            log("⚠️ 设计超时，强制终止");
            proc->terminate();
            if (!proc->waitForFinished(5000)) {
                proc->kill();
            }
        }
        });

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int exitCode, QProcess::ExitStatus status) {

            stopBusy();
            log(QString("设计进程结束：exitCode=%1, exitStatus=%2")
                .arg(exitCode)
                .arg(status == QProcess::CrashExit ? "CrashExit" : "NormalExit"));

            log(proc->readAllStandardOutput());
            log(proc->readAllStandardError());

            if (exitCode == 0) {
                m_isDesignDone = true;
                emit designFinished();
                log("✅ 设计成功");

                if (m_autoAnalysis) { 
                    m_autoAnalysis = false;
                    onAnalysis();                   // 设计结束→自动分析
                }

            }
            else {
                log("⚠️ 设计失败，退出码非 0");
            }
        }, Qt::UniqueConnection);

    connect(proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        log(QString("⚠️ 进程出错：%1").arg(error));
        });


}


void DesignAnalysisDialog::onNewCase()
{
    QString xmlPath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("新建算例"),
        "new_case.xml",
        QStringLiteral("XML files (*.xml)"));

    if (xmlPath.isEmpty()) return;

    if (!writeExampleXml(xmlPath)) {
        log(QStringLiteral("⚠️ 写入算例 xml 失败"));
        return;
    }

    QFileInfo fi(xmlPath);
    setCaseDir(fi.absolutePath());

    QDir wrDir(caseDir() + "/.wr");
    if (!wrDir.exists())
        QDir(caseDir()).mkdir(".wr");

    log(QStringLiteral("✅ 新建算例成功：") + xmlPath);
}



void DesignAnalysisDialog::exportGeometry(int type, const QString& path)
{
    if (proc->state() == QProcess::Running) return;
    if (caseDir().isEmpty() || !isDesignDone()) {
        log("⚠️ 导出失败：目录未指定或设计未完成");
        return;
    }

    int nStr = streamlineCountEdit->text().toInt();
    int nFlow = 100;
    QString exe = QDir::current().filePath("exportIGES/tranTecpToIGES.exe");
    if (!QFile::exists(exe)) {
        log("⚠️ 导出失败：找不到 tranTecpToIGES.exe");
        return;
    }

    /* 启动导出进程，并把输出写到用户选择的路径 */
    proc->start(exe, { QString::number(nStr),
                       QString::number(nFlow),
                       QString::number(type),
                       path });          // 最后一个参数即目标文件
    proc->waitForFinished(-1);           // 简单阻塞，也可异步
    log(proc->exitCode() == 0 ? "✅ 导出完成：" + path
        : "⚠️ 导出失败！");
}


QString DesignAnalysisDialog::baseDatFileName() const
{
    switch (typeCombo->currentIndex()) {
    case 0: return "fct.dat";          // 乘波体
    case 1: return "fct.dat";          // 楔导乘波体
    case 2: return "icc.dat";          // 密切锥乘波体
    case 3: return "iccfctcenter.dat"; // 单后掠角密切锥乘波体
    case 4: return "iccfctcenter.dat"; // 双后掠角密切锥乘波体
    default: return "icc.dat";
    }
}

void DesignAnalysisDialog::onTypeChanged(int index)
{
    bool isSingle = (index == 3);
    bool isDouble = (index == 4);

    /* 单后掠 */
    backAngleLabel1->setVisible(isSingle);
    backAngleEdit1->setVisible(isSingle);
    curveRatioLabel1->setVisible(isSingle);
    curveRatioEdit1->setVisible(isSingle);
    unitSingleAngle->setVisible(isSingle);

    /* 双后掠 */
    backAngle1Label2->setVisible(isDouble);
    backAngle1Edit2->setVisible(isDouble);
    backAngle2Label2->setVisible(isDouble);
    backAngle2Edit2->setVisible(isDouble);
    curveRatioLabel2->setVisible(isDouble);
    curveRatioEdit2->setVisible(isDouble);
    firstSweepRatioLabel->setVisible(isDouble);
    firstSweepRatioEdit->setVisible(isDouble);
    unitFirstAngle->setVisible(isDouble);
    unitSecondAngle->setVisible(isDouble);
}


void DesignAnalysisDialog::writeStrmLinInputAndRun(int itype, int ifct)
{
    QString fileName = QString("strmLin_input");
    QFile fstrm(QDir(caseDir()).filePath(fileName));
    if (!fstrm.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        log(QString("⚠️ 写 %1 失败").arg(fileName));
        return;
    }

    QTextStream s(&fstrm);
    s << "&strmLinSet\n"
        << "dt = " << timeStepEdit->text() << "\n"
        << "n_strmLin = " << streamlineCountEdit->text() << "\n"
        << "xchord = " << nonDimLengthEdit->text() << "\n"
        << "eps_x = " << lengthTolEdit->text().replace("e", "D", Qt::CaseInsensitive) << "\n"
        << "intpvel = 0\n/\n\n";

    s << "&wave\n"
        << "itype = " << itype << "\n"
        << "ifct = " << ifct << "\n"
        << "mach = " << machEdit->text() << "\n"
        << "shk_theta = " << shockAngleEdit->text() << "\n"
        << "alpha = 0.0\n"
        << "lch = " << lengthEdit->text() << "\n/\n\n";

    s << "&tayM\n"
        << "itm = " << (calcGroup->checkedId() == 1 ? 1 : 0) << "\n"
        << "tmeps = " << angleTolEdit->text().replace("e", "D", Qt::CaseInsensitive) << "\n"
        << "tmdh = " << stepEdit->text().replace("e", "D", Qt::CaseInsensitive) << "\n/\n\n";

    s << "&surfG\n"
        << "il = " << flowEdit->text() << "\n"
        << "idis = 0\n/\n\n";

    s << "&charline\n"
        << "npt = 100\n/\n\n";

    s << "&sweep\n"
        << "npart = 1\n"
        << "nstrcur = 10\n/\n";
    fstrm.close();

    /* 运行 genWaveRider.exe */
    QString exe = QDir::current().filePath("genWaveRider.exe");
    if (!QFile::exists(exe))
    {
        log("⚠️ 找不到 genWaveRider.exe");
        return;
    }

    proc->setWorkingDirectory(caseDir());

    proc->start(exe, {}, QIODevice::ReadOnly);

    //if (!proc->waitForFinished(-1))
    //{
    //    log(QString("⚠️ genWaveRider.exe 运行失败/超时"));
    //    return;
    //}

    //QString outLog = proc->readAllStandardOutput();
    //QString errLog = proc->readAllStandardError();
    //if (!errLog.isEmpty()) log(errLog);
    //if (!outLog.isEmpty()) log(outLog);

    //log(QString("✅ 设计完成"));

    // ✅ 实时日志
    connect(proc, &QProcess::readyReadStandardOutput, this, [this]() {
        QString txt = QString::fromLocal8Bit(proc->readAllStandardOutput()).trimmed();
        if (!txt.isEmpty()) log(txt);
        });
    connect(proc, &QProcess::readyReadStandardError, this, [this]() {
        QString txt = QString::fromLocal8Bit(proc->readAllStandardError()).trimmed();
        if (!txt.isEmpty()) log(txt);
        });
   
}


void DesignAnalysisDialog::startBusy()
{
    m_progress->setVisible(true);
    m_progress->setRange(0, 0);  // busy 动画
}

void DesignAnalysisDialog::stopBusy()
{
    m_progress->setVisible(false);
    m_progress->setRange(0, 1);
    m_progress->setValue(1);
}

// cpp 实现
void DesignAnalysisDialog::runGenIccfctCenter(const QStringList& args,
    std::function<void(bool)> onDone)
{
    QString exe = QDir::current().filePath("genIccfctcenter.exe");
    if (!QFile::exists(exe)) {
        log("⚠️ 找不到 genIccfctcenter.exe");
        onDone(false);
        return;
    }

    // 用临时进程，不干扰主 proc
    QProcess* gProc = new QProcess(this);
    gProc->setWorkingDirectory(caseDir());

    connect(gProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [gProc, onDone](int code, QProcess::ExitStatus) {
            QString out = QString::fromLocal8Bit(gProc->readAllStandardOutput());
            QString err = QString::fromLocal8Bit(gProc->readAllStandardError());
            if (!out.isEmpty()) gProc->parent()->findChild<QTextEdit*>("outputLog")->append(out);
            if (!err.isEmpty()) gProc->parent()->findChild<QTextEdit*>("outputLog")->append(err);
            gProc->deleteLater();
            onDone(code == 0);
        });

    gProc->start(exe, args, QIODevice::ReadOnly);
}

void DesignAnalysisDialog::runLowerProcessor(int nStr, int nFlow,
    std::function<void(bool)> onDone)
{
    QString exe = QDir::current().filePath("lowerProcessor.exe");
    if (!QFile::exists(exe)) {
        log("⚠️ 找不到 lowerProcessor.exe");
        onDone(false);
        return;
    }

    QProcess* lProc = new QProcess(this);
    lProc->setWorkingDirectory(caseDir());

    connect(lProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [lProc, onDone](int code, QProcess::ExitStatus) {
            QString out = QString::fromLocal8Bit(lProc->readAllStandardOutput());
            QString err = QString::fromLocal8Bit(lProc->readAllStandardError());
            if (!out.isEmpty()) lProc->parent()->findChild<QTextEdit*>("outputLog")->append(out);
            if (!err.isEmpty()) lProc->parent()->findChild<QTextEdit*>("outputLog")->append(err);
            lProc->deleteLater();
            onDone(code == 0);
        });

    lProc->start(exe, { QString::number(nStr), QString::number(nFlow) }, QIODevice::ReadOnly);
}


void DesignAnalysisDialog::continueAfterIccDatReady()
{
    // 基准流场文件已生成/已存在，直接拷贝到工作目录
    QString baseDat = currentMeta().baseDat;
    QString dst = QDir(caseDir()).filePath(baseDat);

    // 如果是“单/双后掠”且用户选择“计算”，跳过文件选择
    bool isSingleSweep = (typeCombo->currentIndex() == 3);
    bool isDoubleSweep = (typeCombo->currentIndex() == 4);

    if ((isSingleSweep || isDoubleSweep) && (calcGroup->checkedId() == 1)) {
        log("计算模式：跳过基准流场选择，由计算生成");
    }
    else {
        QString filter = QString("基准流场文件 (%1);;所有文件 (*)").arg(baseDat);
        QString src = QFileDialog::getOpenFileName(
            this,
            QStringLiteral("请选择基准流场文件（%1）").arg(baseDat),
            QDir::currentPath(),
            filter);
        if (src.isEmpty()) {
            log("基准流场选择被取消，设计终止。");
            return;
        }

        if (QFile::exists(dst) && !QFile::remove(dst)) {
            log("⚠️ 目标文件无法删除，可能是被占用或无权限");
            return;
        }

        if (!QFile::copy(src, dst)) {
            log("⚠️ 基准流场拷贝失败！");
            return;
        }
        log("基准流场拷贝成功：" + src + " → " + dst);
    }

    // 直接启动“单/双后掠”异步设计链
    startBusy();  // 进度条开始转

    int nStr = streamlineCountEdit->text().toInt();
    int nFlow = flowEdit->text().toInt();

    // 下表面
    disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this, nStr, nFlow](int code, QProcess::ExitStatus) {
            if (code != 0) { stopBusy(); log("⚠️ 下表面设计失败"); return; }
            log("✅ 下表面完成 → 开始上表面");

            // 上表面
            disconnect(proc, SIGNAL(finished(int, QProcess::ExitStatus)), nullptr, nullptr);
            connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                this, [this, nStr, nFlow](int code2, QProcess::ExitStatus) {
                    if (code2 != 0) { stopBusy(); log("⚠️ 上表面设计失败"); return; }
                    log("✅ 上表面完成");

                    // lowerProcessor（双后掠）
                    if (typeCombo->currentIndex() == 4) {
                        QString procExe = QDir::current().filePath("lowerProcessor.exe");
                        QProcess* lowProc = new QProcess(this);
                        lowProc->setWorkingDirectory(caseDir());
                        connect(lowProc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                            this, [this, lowProc](int c3) {
                                lowProc->deleteLater();
                                stopBusy();
                                if (c3 == 0) {
                                    log("✅ lower.dat 后处理完成");
                                    m_isDesignDone = true;
                                    emit designFinished();
                                    if (m_autoAnalysis) { m_autoAnalysis = false; onAnalysis(); }
                                }
                                else {
                                    log("⚠️ lowerProcessor 失败");
                                }
                            });
                        lowProc->start(procExe, { QString::number(nStr), QString::number(nFlow) });
                    }
                    else {
                        // 单后掠直接结束
                        stopBusy();
                        m_isDesignDone = true;
                        emit designFinished();
                        if (m_autoAnalysis) { m_autoAnalysis = false; onAnalysis(); }
                    }
                });
            writeStrmLinInputAndRun(1, 5);  // 上表面
        });
    writeStrmLinInputAndRun(8, 5);  // 下表面
}


