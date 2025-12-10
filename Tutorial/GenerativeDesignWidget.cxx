#include "GenerativeDesignWidget.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QTextEdit>
#include <QComboBox>
#include <QLineEdit>
#include <QFileDialog>
#include <QMessageBox>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>
#include <QFile>
#include <QDir>
#include <QDateTime>
#include <QGroupBox>
#include <QSlider>
#include <QProgressBar>
#include <QFileInfo>
#include <QTimer>
#include <QtMath>      // qSqrt
#include <QTextStream>
#include <QThread>


GenerativeDesignWidget::GenerativeDesignWidget(QWidget* parent)
    : QWidget(parent), m_caseDir(""), m_process(nullptr)
{
    setWindowTitle(QStringLiteral("生成式设计"));

    // 类型下拉
    m_typeCombo = new QComboBox;
    m_typeCombo->addItems({ QStringLiteral("双后掠角乘波体"),
                           QStringLiteral("单后掠角乘波体"),
                           QStringLiteral("锥导乘波体") });

    // 实际长度仍用 QLineEdit（没有范围限制）
    m_lengthEdit = new QLineEdit("20.000");

    // 日志输出框
    m_log = new QTextEdit;
    m_log->setReadOnly(true);

    // 进度条（不确定进度时为“忙碌”）
    m_progress = new QProgressBar;
    m_progress->setVisible(false);
    m_progress->setRange(0, 0); // 0..0 表示 busy animation

    // helper：创建 ParamControl（不使用复杂的 lambda capture，确保兼容性）
    auto createParamControl = [&](const QString& key, double minv, double maxv, double initv) {
        ParamControl pc;
        pc.slider = new QSlider(Qt::Horizontal);
        pc.slider->setRange(0, 1000); // 1000 步精度
        pc.minVal = minv;
        pc.maxVal = maxv;
        pc.valueLabel = new QLabel(QString::number(initv, 'f', 3));

        // 在 slider 上保存键名，便于槽读取
        pc.slider->setProperty("paramName", key);

        // 连接：使用旧式 SIGNAL/SLOT 到我们的 slot onSliderValueChanged()
        connect(pc.slider, SIGNAL(valueChanged(int)), this, SLOT(onSliderValueChanged()));

        // 初始化 slider 位置
        int pos = int((initv - minv) / (maxv - minv) * 1000.0);
        if (pos < 0) pos = 0;
        if (pos > 1000) pos = 1000;
        pc.slider->setValue(pos);

        m_params.insert(key, pc);
        };

    // 默认以 model0 的范围和默认值初始化
    createParamControl(QStringLiteral("马赫数"), 5.01, 9.99, 8.50);
    createParamControl(QStringLiteral("升阻比"), 8.38, 10.28, 9.20);
    createParamControl(QStringLiteral("升力系数"), 34.04, 49.44, 42.00);
    createParamControl(QStringLiteral("长宽比"), 2.16, 3.10, 2.70);
    createParamControl(QStringLiteral("容积率"), 0.068, 0.098, 0.085);

    // 布局
    QGridLayout* g = new QGridLayout;
    g->addWidget(new QLabel(QStringLiteral("类型")), 0, 0);
    g->addWidget(m_typeCombo, 0, 1, 1, 2);

    int row = 1;
    // 先放实际长度（放在上面）
    g->addWidget(new QLabel(QStringLiteral("实际长度")), row, 0);
    g->addWidget(m_lengthEdit, row, 1);
    g->addWidget(new QLabel(QStringLiteral("米")), row, 2);
    row++;

    // 参数滑条（按顺序添加）
    QStringList paramOrder = { QStringLiteral("马赫数"), QStringLiteral("升阻比"),
                               QStringLiteral("升力系数"), QStringLiteral("长宽比"),
                               QStringLiteral("容积率") };
    for (const QString& key : paramOrder) {
        QLabel* nameLabel = new QLabel(key);
        g->addWidget(nameLabel, row, 0);
        g->addWidget(m_params[key].slider, row, 1);
        g->addWidget(m_params[key].valueLabel, row, 2);
        row++;
    }

    // 当类型切换时更新滑条范围
    connect(m_typeCombo, SIGNAL(currentIndexChanged(int)), this, SLOT(updateSliderRanges(int)));
    connect(m_typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
        this, &GenerativeDesignWidget::handleCSTParameters);

    g->setVerticalSpacing(20);   // 行距


    QPushButton* designBtn = new QPushButton(QStringLiteral("生成"));
    QPushButton* saveBtn = new QPushButton(QStringLiteral("保存"));
    QPushButton* loadBtn = new QPushButton(QStringLiteral("加载"));

    connect(designBtn, SIGNAL(clicked()), this, SLOT(onDesign()));
    connect(saveBtn, SIGNAL(clicked()), this, SLOT(onSaveXml()));
    connect(loadBtn, SIGNAL(clicked()), this, SLOT(onLoadXml()));


    setStyleSheet(
        "QLineEdit, QComboBox, QStringList, QLabel, QPushButton{"
        "   min-height:30px;"       // 统一行高
        "   font-size:13px;"        // 顺便调字体
        "}"
    );
    m_typeCombo->setFixedWidth(200);   // 下拉栏最宽


    QGroupBox* designBox = new QGroupBox(QStringLiteral("生成式设计"));
    QVBoxLayout* designLay = new QVBoxLayout(designBox);
    designBox->setLayout(designLay);
    designLay->addLayout(g);

    QGroupBox* outputBox = new QGroupBox(QStringLiteral("输出"));
    QVBoxLayout* outputLay = new QVBoxLayout(outputBox);
    outputLay->addWidget(m_log);
    outputLay->addWidget(m_progress);
    outputBox->setLayout(outputLay);

    QHBoxLayout* hb = new QHBoxLayout;
    hb->addWidget(designBtn);
    hb->addWidget(saveBtn);
    hb->addWidget(loadBtn);
    hb->addStretch();

    QVBoxLayout* vb = new QVBoxLayout(this);
    vb->addWidget(designBox);
    vb->addLayout(hb);
    vb->addWidget(outputBox);

    // 设置初始 slider label 显示（确保 label 与 slider 初始同步）
    for (const QString& key : paramOrder) {
        ParamControl& pc = m_params[key];
        double val = pc.minVal + (pc.maxVal - pc.minVal) * pc.slider->value() / 1000.0;
        pc.valueLabel->setText(QString::number(val, 'f', 3));
    }
}

void GenerativeDesignWidget::log(const QString& s)
{
    m_log->append(QString("[%1] %2").arg(QDateTime::currentDateTime().toString("hh:mm:ss"), s));
}

// 槽：当任何 slider 的值变化时调用（通过 sender()->property("paramName") 获取对应参数）
void GenerativeDesignWidget::onSliderValueChanged()
{
    QObject* obj = sender();
    if (!obj) return;
    QVariant v = obj->property("paramName");
    if (!v.isValid()) return;
    QString key = v.toString();
    if (!m_params.contains(key)) return;

    ParamControl& pc = m_params[key];
    int pos = pc.slider->value();
    double val = pc.minVal + (pc.maxVal - pc.minVal) * pos / 1000.0;
    pc.valueLabel->setText(QString::number(val, 'f', 3));
}


/*================== 以下全部为新增或重写 ==================*/
bool GenerativeDesignWidget::ensureCaseDir()
{
    if (m_caseDir.isEmpty())
    {
        QString xml = QFileDialog::getSaveFileName(this, "新建算例", "new_generative.xml", "*.xml");
        if (xml.isEmpty()) return false;
        if (!writeExampleXml(xml)) return false;
        m_caseDir = QFileInfo(xml).absolutePath();
    }
    QDir wr(m_caseDir + "/.wr");
    if (!wr.exists()) QDir(m_caseDir).mkdir(".wr");
    return true;
}




/* --------------------------------------------------
 * 1. 用户点击“生成”：只干两件事——确保目录、启动 CGAN
 * -------------------------------------------------- */
void GenerativeDesignWidget::onDesign()
{

    if (m_caseDir.isEmpty()) {
        log(QStringLiteral("生成失败：请先指定或新建算例目录"));
        return;
    }

    if (m_process) {
        log(QStringLiteral("已有生成任务正在进行中。请等待其完成。"));
        return;
    }

    /* 保存当前参数 */
    QString xmlPath = QDir(m_caseDir).filePath("current_case.xml");
    if (!writeExampleXml(xmlPath)) { log("写 current_case.xml 失败"); return; }

    // 读取参数（滑条值）
    auto getVal = [&](const QString& key)->QString {
        ParamControl& pc = m_params[key];
        double v = pc.minVal + (pc.maxVal - pc.minVal) * pc.slider->value() / 1000.0;
        return QString::number(v, 'f', 3);
        };


    int modelType = m_typeCombo->currentIndex();
    QString mach = getVal(QStringLiteral("马赫数"));
    QString ld = getVal(QStringLiteral("升阻比"));
    QString lift = getVal(QStringLiteral("升力系数"));
    QString aspect = getVal(QStringLiteral("长宽比"));
    QString volume = getVal(QStringLiteral("容积率"));
    QString lengthStr = m_lengthEdit->text();

    QString exePath = QDir::currentPath() + "/CGAN_Generator.exe";
    QStringList args;
    args << QString::number(modelType) << mach << ld << lift << aspect << volume;

    // 立刻输出启动前日志（不会被阻塞）
    log(QStringLiteral("开始生成式设计…"));
    log(QStringLiteral("程序所在目录: ") + QDir::currentPath());
    log(QStringLiteral("程序工作目录: ") + m_caseDir);
    log(QStringLiteral("CGAN_Generator.exe 路径: ") + exePath);
    log(QStringLiteral("调用CGAN_Generator 参数: %1").arg(args.join(" ")));

    // prepare process
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_caseDir);
    m_process->setProcessChannelMode(QProcess::MergedChannels); // 合并 stdout/stderr

    // 显示 busy 进度
    m_progress->setVisible(true);
    m_progress->setRange(0, 0);

    // 当有输出可读时实时追加到日志
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        QByteArray ba = m_process->readAllStandardOutput();
        if (!ba.isEmpty()) {
            QString text = QString::fromLocal8Bit(ba);
            QStringList lines = text.split(QRegExp("[\r\n]"), QString::SkipEmptyParts);
            for (const QString& L : lines) log(L.trimmed());
        }
        });

    // finished
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int code, QProcess::ExitStatus status) {
            Q_UNUSED(status);
            log(QStringLiteral("生成完成，退出码：%1").arg(code));
            m_progress->setVisible(false);
            m_progress->setRange(0, 1);
            m_progress->setValue(1);
            if (m_process) {
                m_process->deleteLater();
                m_process = nullptr;
            }

            // 处理生成的 CST 参数
            handleCSTParameters(code);
        });

    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, &GenerativeDesignWidget::onCganFinished);


    QTimer::singleShot(300000, this, [this]() { // 5 分钟超时
        if (m_process && m_process->state() != QProcess::NotRunning) {
            log("超时：强制终止生成器");
            m_process->terminate();
            if (!m_process->waitForFinished(5000)) {
                m_process->kill();
            }
        }
        });

    // start
    m_process->start(exePath, args);
    if (!m_process->waitForStarted(3000)) {
        log(QStringLiteral("启动 CGAN_Generator.exe 失败！"));
        stopBusy();
        m_progress->setVisible(false);
        m_process->deleteLater();
        m_process = nullptr;
        return;
    }

}


/* --------------------------------------------------
 * 2. CGAN 完全结束后才写任何输入文件
 * -------------------------------------------------- */
void GenerativeDesignWidget::onCganFinished(int exitCode)
{
    m_progress->setVisible(false);
    if (m_process) {
        m_process->deleteLater();
        m_process = nullptr;
    }
    if (exitCode != 0) {
        log("❌ CGAN 退出码非 0，终止");
        return;
    }
    log("✅ CGAN 完成，开始后续设计链");
    runDesignPhase();          // 这里才写 strmLin_input / swpicc_input
}



void GenerativeDesignWidget::runDesignPhase()
{
    m_designDone = false;
    m_progress->setVisible(true);
    m_progress->setRange(0, 0);

    /* ---- 1. 写 strmLin_input ---- */
    QString fileName = "strmLin_input";
    QFile f(QDir(m_caseDir).filePath(fileName));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        log("写 strmLin_input 失败"); return;
    }
    QTextStream s(&f);
    s << "&strmLinSet\n"
        << "dt = 0.01\n"
        << "n_strmLin = 60\n"
        << "xchord = 1.0\n"
        << "eps_x = 1D-6\n"
        << "intpvel = 0\n/\n\n";
    s << "&wave\n"
        << "itype = 8\n"      // 8=密切锥下表面
        << "ifct = 5\n"
        << "mach = " << m_params["马赫数"].valueLabel->text() << "\n"
        << "shk_theta = 12.5\n"
        << "alpha = 0.0\n"
        << "lch = " << m_lengthEdit->text() << "\n/\n\n";
    s << "&tayM\n"
        << "itm = 1\n"
        << "tmeps = 1D-6\n"
        << "tmdh = -5D-5\n/\n\n";
    s << "&surfG\n"
        << "il = 100\n"
        << "idis = 0\n/\n\n";
    s << "&charline\n"
        << "npt = 100\n/\n\n";
    s << "&sweep\n"
        << "npart = 5\n"
        << "nstrcur = 10\n/\n";
    f.close();

    /* ---- 2. 写 swpicc_input（单/双后掠） ---- */
    int idx = m_typeCombo->currentIndex();   // 0双 1单 2锥
    if (idx <= 1)
    {
        QFile sw(QDir(m_caseDir).filePath("swpicc_input"));
        if (!sw.open(QIODevice::WriteOnly | QIODevice::Text))
        {
            log("写 swpicc_input 失败"); return;
        }
        QTextStream ss(&sw);
        ss << "&icc\n";
        int nStr = 60;
        int n1 = nStr / 2;
        int n2 = nStr - n1;
        ss << "npart = 5\n";
        ss << "np = " << n1 << ", " << n2 << "\n";
        ss << "lam1 = 75\n";   // 固定先用 75°/60°，可改成界面输入
        ss << "lam2 = 60\n";
        ss << "beta = 12.5\n";
        ss << "la = " << m_lengthEdit->text() << "\n";
        ss << "ltot = 4.0\n";
        ss << "lr1 = 0.9\n";
        ss << "lr2 = 0.5\n";
        ss << "lr5 = 0.3\n";
        ss << "rft = 0.5\n";
        ss << "z0 = -5.0\n";
        ss << "x0 = " << QString::number(-2.0 * m_lengthEdit->text().toDouble()) << "\n";
        ss << "dr_ratio = 0.15\n/\n\n";
        ss << "&centpart\n"
            << "lcent = 0.0\n"
            << "ncent = 0\n/\n";
        sw.close();
    }

    /* ---- 3. 计算模式：先跑 genIccfctcenter.exe ---- */
    // 提取 CST 参数
    QString logText = m_log->toPlainText();
    QRegularExpression re(R"((\d+\.\d+),\s*(\d+\.\d+),\s*(\d+\.\d+),\s*(\d+\.\d+))");
    QRegularExpressionMatch m = re.match(logText);
    if (!m.hasMatch())
    {
        log("⚠️ 未提取到 CST 参数，无法继续"); stopBusy(); return;
    }
    QStringList c = m.capturedTexts();   // 0 整串 1 2 3 4
    QString lam1 = c[1], lam2 = c[2], lp0 = c[3], lp1 = c[4];

    QString exe = QDir::currentPath() + "/genIccfctcenter.exe";
    QStringList args;
    args << "--Ma" << m_params["马赫数"].valueLabel->text()
        << "--la" << m_lengthEdit->text()
        << "--lp0" << lp0
        << "--lp1" << (idx == 1 ? QString::number(1 - lp0.toDouble()) : lp1)
        << "--lam1" << lam1
        << "--lam2" << (idx == 1 ? "1" : lam2)
        << "--beta" << "12.5"
        << "--npt" << "20"
        << "--out" << QDir(m_caseDir).filePath("iccfctcenter.dat");

    log("调用 genIccfctcenter.exe 参数: " + args.join(" "));
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_caseDir);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(m_process, &QProcess::readyReadStandardOutput,
        this, [this]() {
            QString txt = QString::fromLocal8Bit(m_process->readAllStandardOutput());
            if (!txt.isEmpty()) log(txt.trimmed());
        });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this](int code, QProcess::ExitStatus) {
            if (code == 0) { log("✅ iccfctcenter.dat 已生成"); continueAfterIccDatReady(); }
            else { log("❌ genIccfctcenter 失败"); stopBusy(); }
            m_process->deleteLater(); m_process = nullptr;
        });
    m_process->start(exe, args);
    if (!m_process->waitForStarted(3000))
    {
        log("启动 genIccfctcenter.exe 失败"); stopBusy(); m_process->deleteLater(); m_process = nullptr;
    }
}

void GenerativeDesignWidget::continueAfterIccDatReady()
{
    /* ---- 4. 跑两次 genWaveRider：下表面 8/5 → 上表面 1/5 ---- */
    writeStrmLinInputAndRun(8, 5);
}

void GenerativeDesignWidget::writeStrmLinInputAndRun(int itype, int ifct)
{
    /* 仅重写 &wave 段即可，其余与前面一致 */
    QFile f(QDir(m_caseDir).filePath("strmLin_input"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        log("重写 strmLin_input 失败"); stopBusy(); return;
    }
    QTextStream s(&f);
    s << "&strmLinSet\n"
        << "dt = 0.01\n"
        << "n_strmLin = 60\n"
        << "xchord = 1.0\n"
        << "eps_x = 1D-6\n"
        << "intpvel = 0\n/\n\n";
    s << "&wave\n"
        << "itype = " << itype << "\n"
        << "ifct = " << ifct << "\n"
        << "mach = " << m_params["马赫数"].valueLabel->text() << "\n"
        << "shk_theta = 12.5\n"
        << "alpha = 0.0\n"
        << "lch = " << m_lengthEdit->text() << "\n/\n\n";
    s << "&tayM\n"
        << "itm = 1\n" 
        << "tmeps = 1D-6\n"
        << "tmdh = -5D-5\n/\n\n";
    s << "&surfG\n"
        << "il = 100\n"
        << "idis = 0\n/\n\n";
    s << "&charline\n"
        << "npt = 100\n/\n\n";
    s << "&sweep\n"
        << "npart = 5\n"
        << "nstrcur = 10\n/\n";
    f.close();

    QString exe = QDir::currentPath() + "/genWaveRider.exe";
    if (!QFile::exists(exe))
    {
        log("找不到 genWaveRider.exe"); stopBusy(); return;
    }


    if (m_process) m_process->deleteLater();
    m_process = new QProcess(this);
    m_process->setWorkingDirectory(m_caseDir);
    //m_process->setProcessChannelMode(QProcess::MergedChannels);
    m_process->start(exe, QStringList());
    if (!m_process->waitForStarted(3000)) {
        log("启动 genWaveRider.exe 失败"); stopBusy(); return;
    }
    // ===== 阻塞等待完全结束 =====
    m_process->waitForFinished(-1);          // -1 = 永远等
    int code = m_process->exitCode();
    QString stdOut = QString::fromLocal8Bit(m_process->readAllStandardOutput());
    if (!stdOut.isEmpty()) m_log->append(stdOut.trimmed());

    // 先释放
    m_process->deleteLater();
    m_process = nullptr;

    QThread::msleep(800);  // 实测 800ms 足够

    // 手工链式
    if (code != 0) {
        log("❌ genWaveRider 退出码=" + QString::number(code));
        stopBusy();
        return;
    }

    if (itype == 8) {
        log("✅ 下表面完成 → 开始上表面");
        writeStrmLinInputAndRun(1, 5);          // 阻塞再跑
    }
    else {
        if (m_typeCombo->currentIndex() == 0) { // 双后掠
            log("✅ 上表面完成 → 开始 lowerProcessor");
            QString procExe = QDir::currentPath() + "/lowerProcessor.exe";
            QProcess p(this);
            p.setWorkingDirectory(m_caseDir);
            p.start(procExe, { "60", "100" });
            if (!p.waitForStarted(3000)) {
                log("启动 lowerProcessor.exe 失败");
                stopBusy(); return;
            }
            p.waitForFinished(-1);
            int c = p.exitCode();
            if (c == 0) log("✅ lowerProcessor 完成");
            else        log("❌ lowerProcessor 失败");
        }
        else {
            log("✅ 上表面完成，设计链结束");
        }
        stopBusy();
        m_designDone = true;
    }


    //connect(m_process, &QProcess::readyReadStandardOutput,
    //    this, [this]() { m_log->append(QString::fromLocal8Bit(m_process->readAllStandardOutput()).trimmed()); });
    //connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
    //    this, [this, itype](int code, QProcess::ExitStatus) {
    //        // 1. 先释放旧进程
    //        m_process->deleteLater();
    //        m_process = nullptr;

    //        if (code != 0) {
    //            log("❌ genWaveRider 退出码=" + QString::number(code));
    //            stopBusy();
    //            return;
    //        }

    //        // 2. 让文件句柄真正关闭
    //        QTimer::singleShot(300, this, [this, itype]() {
    //            if (itype == 8) {
    //                log("✅ 下表面完成 → 开始上表面");
    //                writeStrmLinInputAndRun(1, 5);
    //            }
    //            else {
    //                if (m_typeCombo->currentIndex() == 0) { // 双后掠
    //                    log("✅ 上表面完成 → 开始 lowerProcessor");
    //                    QString procExe = QDir::currentPath() + "/lowerProcessor.exe";
    //                    QProcess* p = new QProcess(this);
    //                    p->setWorkingDirectory(m_caseDir);
    //                    connect(p, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
    //                        this, [this, p](int c) {
    //                            p->deleteLater();
    //                            stopBusy();
    //                            if (c == 0) {
    //                                log("✅ lowerProcessor 完成");
    //                                m_designDone = true;
    //                            }
    //                            else {
    //                                log("❌ lowerProcessor 失败");
    //                            }
    //                        });
    //                    p->start(procExe, { "60", "100" });
    //                }
    //                else {
    //                    log("✅ 上表面完成，设计链结束");
    //                    stopBusy();
    //                    m_designDone = true;
    //                }
    //            }
    //            });
    //    });
    //m_process->start(exe, QStringList());
    //if (!m_process->waitForStarted(3000))
    //{
    //    log("启动 genWaveRider.exe 失败"); stopBusy(); m_process->deleteLater(); m_process = nullptr;
    //}
}

void GenerativeDesignWidget::stopBusy()
{
    m_progress->setVisible(false);
    m_progress->setRange(0, 1);
    m_progress->setValue(1);
}

// 占位
void GenerativeDesignWidget::onAnalysis() { /* 接口占位 */ }
void GenerativeDesignWidget::onExportGeometry() { /* 接口占位 */ }

void GenerativeDesignWidget::onSaveXml()
{
    QString f = QFileDialog::getSaveFileName(this, QStringLiteral("保存算例"), "", "*.xml");
    if (f.isEmpty()) return;
    QFile file(f);
    if (!file.open(QIODevice::WriteOnly)) return;
    QXmlStreamWriter w(&file);
    w.writeStartDocument();
    w.writeStartElement("GenerativeCase");
    w.writeTextElement("Type", QString::number(m_typeCombo->currentIndex()));
    // 把滑条当前值写入
    for (auto key : m_params.keys()) {
        ParamControl& pc = m_params[key];
        double v = pc.minVal + (pc.maxVal - pc.minVal) * pc.slider->value() / 1000.0;
        w.writeTextElement(key, QString::number(v, 'f', 6));
    }
    w.writeTextElement("Length", m_lengthEdit->text());
    w.writeEndElement();
    file.close();
    log(QStringLiteral("xml 已保存：") + f);
}

void GenerativeDesignWidget::onLoadXml()
{
    QString f = QFileDialog::getOpenFileName(this, QStringLiteral("加载算例"), "", "*.xml");
    if (f.isEmpty()) return;
    QFile file(f);
    if (!file.open(QIODevice::ReadOnly)) return;
    QXmlStreamReader r(&file);
    QMap<QString, double> values;
    int typeIdx = 0;
    while (!r.atEnd()) {
        if (r.readNext() == QXmlStreamReader::StartElement) {
            QString name = r.name().toString();
            if (name == "Type") {
                bool ok = false;
                int idx = r.readElementText().toInt(&ok);
                if (ok) typeIdx = idx;
            }
            else if (name == "Length") {
                m_lengthEdit->setText(r.readElementText());
            }
            else {
                // 努力解析为数值（如果不是参数标签则忽略）
                QString txt = r.readElementText();
                bool ok = false;
                double d = txt.toDouble(&ok);
                if (ok) values.insert(name, d);
            }
        }
    }
    file.close();

    // 应用 type 和参数值（若存在）
    m_typeCombo->setCurrentIndex(typeIdx);
    for (auto key : values.keys()) {
        if (!m_params.contains(key)) continue;
        double val = values[key];
        ParamControl& pc = m_params[key];
        // clamp
        if (val < pc.minVal) val = pc.minVal;
        if (val > pc.maxVal) val = pc.maxVal;
        int pos = int((val - pc.minVal) / (pc.maxVal - pc.minVal) * 1000.0);
        pc.slider->setValue(pos);
        pc.valueLabel->setText(QString::number(val, 'f', 3));
    }

    setCaseDir(QFileInfo(f).absolutePath());
    log(QStringLiteral("算例已加载：") + f);
}

void GenerativeDesignWidget::onNewCase()
{
    QString xmlPath = QFileDialog::getSaveFileName(this, QStringLiteral("新建算例"), "new_generative.xml", "*.xml");
    if (xmlPath.isEmpty()) return;
    if (!writeExampleXml(xmlPath)) { log(QStringLiteral("写入失败")); return; }
    setCaseDir(QFileInfo(xmlPath).absolutePath());
    log(QStringLiteral("新建算例成功：") + xmlPath);
}

bool GenerativeDesignWidget::writeExampleXml(const QString& filePath)
{
    QFile f(filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    QXmlStreamWriter w(&f);
    w.writeStartDocument();
    w.writeStartElement("GenerativeCase");
    w.writeTextElement("Type", QString::number(m_typeCombo->currentIndex()));
    for (auto key : m_params.keys()) {
        ParamControl& pc = m_params[key];
        double v = pc.minVal + (pc.maxVal - pc.minVal) * pc.slider->value() / 1000.0;
        w.writeTextElement(key, QString::number(v, 'f', 6));
    }
    w.writeTextElement("Length", m_lengthEdit->text());
    w.writeEndElement();
    f.close();
    return true;
}

// 根据模型类型更新 sliders 的 min/max（slot）
void GenerativeDesignWidget::updateSliderRanges(int model)
{
    struct Range { double min, max; };
    QMap<QString, Range> ranges;
    if (model == 0) {
        ranges = {
            {QStringLiteral("马赫数"), {5.01, 9.99}},
            {QStringLiteral("升阻比"), {8.38, 10.28}},
            {QStringLiteral("升力系数"), {34.04, 49.44}},
            {QStringLiteral("长宽比"), {2.16, 3.10}},
            {QStringLiteral("容积率"), {0.068, 0.098}}
        };
    }
    else if (model == 1) {
        ranges = {
            {QStringLiteral("马赫数"), {5.00, 10.00}},
            {QStringLiteral("升阻比"), {8.78, 11.27}},
            {QStringLiteral("升力系数"), {36.62, 63.99}},
            {QStringLiteral("长宽比"), {1.54, 2.00}},
            {QStringLiteral("容积率"), {0.037, 0.100}}
        };
    }
    else {
        ranges = {
            {QStringLiteral("马赫数"), {5.00, 9.99}},
            {QStringLiteral("升阻比"), {4.70, 9.96}},
            {QStringLiteral("升力系数"), {33.70, 50.10}},
            {QStringLiteral("长宽比"), {2.10, 3.30}},
            {QStringLiteral("容积率"), {0.067, 0.100}}
        };
    }

    for (auto key : ranges.keys()) {
        if (!m_params.contains(key)) continue;
        ParamControl& pc = m_params[key];
        // 更新 min/max 并把 slider 置于中间位置
        pc.minVal = ranges[key].min;
        pc.maxVal = ranges[key].max;
        pc.slider->setValue(500);
        double mid = (pc.minVal + pc.maxVal) / 2.0;
        pc.valueLabel->setText(QString::number(mid, 'f', 3));
    }

    log(QStringLiteral("模型切换：参数范围已更新"));
}



void GenerativeDesignWidget::handleCSTParameters(int exitCode)
{
    if (exitCode != 0) {
        log(QStringLiteral("生成器退出码非 0，跳过后续处理"));
        return;
    }

    /* ---------- 提取 CST 参数（保险版） ---------- */
    QString logText = m_log->toPlainText();

    /* 1. 只找最后一行含 4 个浮点的日志 */
    QString line;
    const QRegularExpression lineRe(R"(.*(\-?\d+\.\d+),\s*(\-?\d+\.\d+),\s*(\-?\d+\.\d+),\s*(\-?\d+\.\d+).*)");
    for (const QString& l : logText.split('\n')) {
        if (lineRe.match(l.trimmed()).hasMatch())
            line = l.trimmed();          // 只保留最后一行
    }
    if (line.isEmpty()) {
        log(QStringLiteral("未找到有效的 CST 参数行"));
        return;
    }

    /* 2. 去掉时间戳、[]、变量名等，只留数字和逗号 */
    line = line.mid(line.indexOf(']') + 1)        // 去掉 "[hh:mm:ss]"
        .remove(QRegularExpression(R"([^\d.,\-])")); // 只保留数字、点、负号、逗号

    /* 3. 正则提取 4 段数字 */
    static const QRegularExpression valRe(R"((\-?\d+\.\d+))");
    QRegularExpressionMatchIterator it = valRe.globalMatch(line);
    QStringList v;
    while (it.hasNext() && v.size() < 4) v << it.next().captured(0);
    if (v.size() != 4) {
        log(QStringLiteral("CST 参数数量不等于 4"));
        return;
    }

    QString lam1 = v[0];
    QString lam2 = v[1];
    QString lp0 = v[2];
    QString lp1 = v[3];

    log(QStringLiteral("提取的 CST 参数："));
    log(QStringLiteral("--lam1: ") + lam1);
    log(QStringLiteral("--lam2: ") + lam2);
    log(QStringLiteral("--lp0: ") + lp0);
    log(QStringLiteral("--lp1: ") + lp1);

    // 根据选择的类型调用 genIccfctcenter.exe
    int modelType = m_typeCombo->currentIndex();
    QString mach = m_params[QStringLiteral("马赫数")].valueLabel->text();
    QString lengthStr = m_lengthEdit->text();

    QString exePath = QDir::currentPath() + "/genIccfctcenter.exe";
    QStringList args;

    if (modelType == 0) { // 双后掠角乘波体
        args << "--Ma" << mach
            << "--la" << lengthStr
            << "--lp0" << lp0
            << "--lp1" << lp1
            << "--lam1" << lam1
            << "--lam2" << lam2
            << "--beta" << "12.5"
            << "--npt" << "60"
            << "--out" << QDir(m_caseDir).filePath("iccfctcenter.dat");
    }
    else if (modelType == 1) { // 单后掠角乘波体
        args << "--Ma" << mach
            << "--la" << lengthStr
            << "--lp0" << lp0
            << "--lp1" << QString::number(1.0 - lp0.toDouble())
            << "--lam1" << lam1
            << "--lam2" << "1"
            << "--beta" << "12.5"
            << "--npt" << "60"
            << "--out" << QDir(m_caseDir).filePath("iccfctcenter.dat");
    }
    else if (modelType == 2) {
        QRegularExpressionMatch m = lineRe.match(logText);
        if (!m.hasMatch()) { log("⚠️ 未提取到 CST 参数"); return; }

        QStringList c = m.capturedTexts(); // 0 整串 1 2 3 4
        int modelType = m_typeCombo->currentIndex();

        double a_y = c[1].toDouble();
        double b_y = c[2].toDouble();
        double t = c[4].toDouble();   // 第 4 个数
        generateFctDat(a_y, b_y, t);
        /* 锥导不需要 ICC 也不需要 WaveRider，直接结束 */
        stopBusy();
        m_designDone = true;
        log("✅ 锥导乘波体 fct.dat 已生成，设计完成");
        return;
    }
    else {
        log(QStringLiteral("不支持的模型类型"));
        return;
    }

    log(QStringLiteral("调用 genIccfctcenter.exe 参数: %1").arg(args.join(" ")));

    //// 启动 genIccfctcenter.exe
    //QProcess* genIccfctcenterProcess = new QProcess(this);
    //genIccfctcenterProcess->setWorkingDirectory(m_caseDir);
    //genIccfctcenterProcess->setProcessChannelMode(QProcess::MergedChannels);

    //connect(genIccfctcenterProcess, &QProcess::readyReadStandardOutput, this, [this, genIccfctcenterProcess]() {
    //    QByteArray ba = genIccfctcenterProcess->readAllStandardOutput();
    //    if (!ba.isEmpty()) {
    //        QString text = QString::fromLocal8Bit(ba);
    //        QStringList lines = text.split(QRegExp("[\r\n]"), QString::SkipEmptyParts);
    //        for (const QString& L : lines) log(L.trimmed());
    //    }
    //    });

    //connect(genIccfctcenterProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
    //    this, [this, genIccfctcenterProcess](int code, QProcess::ExitStatus status) {
    //        Q_UNUSED(status);
    //        log(QStringLiteral("genIccfctcenter.exe 退出码：%1").arg(code));
    //        if (code == 0) {
    //            log(QStringLiteral("iccfctcenter.dat 已生成"));
    //            // 继续后续操作，如运行 genwaverider.exe
    //            runGenWaverider();
    //        }
    //        else {
    //            log(QStringLiteral("生成 iccfctcenter.dat 失败"));
    //        }
    //        genIccfctcenterProcess->deleteLater();
    //    });

    //genIccfctcenterProcess->start(exePath, args);
    //if (!genIccfctcenterProcess->waitForStarted(3000)) {
    //    log(QStringLiteral("启动 genIccfctcenter.exe 失败！"));
    //    genIccfctcenterProcess->deleteLater();
    //    return;
    //}

    /* ----------  同步阻塞版本  ---------- */
    QProcess genIccfctcenterProcess;                 // 栈对象，自动回收
    genIccfctcenterProcess.setWorkingDirectory(m_caseDir);
    genIccfctcenterProcess.setProcessChannelMode(QProcess::MergedChannels);

    genIccfctcenterProcess.start(exePath, args);
    if (!genIccfctcenterProcess.waitForStarted(3000)) {
        log(QStringLiteral("启动 genIccfctcenter.exe 失败！"));
        return;                                  // 直接返回，不再往下走
    }

    // 一直阻塞到进程结束，超时 5 min（300 000 ms）
    if (!genIccfctcenterProcess.waitForFinished(300000)) {
        genIccfctcenterProcess.kill();
        log(QStringLiteral("genIccfctcenter.exe 超时被杀"));
        return;
    }

    // 读取全部输出
    QByteArray ba = genIccfctcenterProcess.readAllStandardOutput();
    if (!ba.isEmpty()) {
        QString text = QString::fromLocal8Bit(ba);
        for (const QString& L : text.split(QRegExp("[\r\n]"), QString::SkipEmptyParts))
            log(L.trimmed());
    }

    int code = genIccfctcenterProcess.exitCode();
    log(QStringLiteral("genIccfctcenter.exe 退出码：%1").arg(code));
    if (code == 0) {
        log(QStringLiteral("iccfctcenter.dat 已生成"));
        runGenWaverider();          // 继续链条
    } else {
        log(QStringLiteral("生成 iccfctcenter.dat 失败"));
    }
    /* ----------  同步阻塞结束  ---------- */
}

void GenerativeDesignWidget::runGenWaverider()
{
    QString exePath = QDir::currentPath() + "/genwaverider.exe";
    

    QProcess* genWaveriderProcess = new QProcess(this);
    genWaveriderProcess->setWorkingDirectory(m_caseDir);
    genWaveriderProcess->setProcessChannelMode(QProcess::MergedChannels);

    connect(genWaveriderProcess, &QProcess::readyReadStandardOutput, this, [this, genWaveriderProcess]() {
        QByteArray ba = genWaveriderProcess->readAllStandardOutput();
        if (!ba.isEmpty()) {
            QString text = QString::fromLocal8Bit(ba);
            QStringList lines = text.split(QRegExp("[\r\n]"), QString::SkipEmptyParts);
            for (const QString& L : lines) log(L.trimmed());
        }
        });

    connect(genWaveriderProcess, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
        this, [this, genWaveriderProcess](int code, QProcess::ExitStatus status) {
            Q_UNUSED(status);
            log(QStringLiteral("genwaverider.exe 退出码：%1").arg(code));
            if (code == 0) {
                log(QStringLiteral("生成完成"));
                //emit designFinished();
            }
            else {
                log(QStringLiteral("生成失败"));
            }
            genWaveriderProcess->deleteLater();
        });

    genWaveriderProcess->start(exePath);
    if (!genWaveriderProcess->waitForStarted(3000)) {
        log(QStringLiteral("启动 genwaverider.exe 失败！"));
        genWaveriderProcess->deleteLater();
        return;
    }
}



/* ---------- 1. 生成 fct.dat 主入口 ---------- */
void GenerativeDesignWidget::generateFctDat(double a_y, double b_y, double t)
{
    QString path = QDir(m_caseDir).filePath("fct.dat");
    QFile  file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        log("❌ 无法写入 fct.dat"); return;
    }

    /* 1. 三点 */
    Point a = paramsToPoints(a_y, b_y, t, 0);
    Point c = paramsToPoints(a_y, b_y, t, 1);
    Point b = paramsToPoints(a_y, b_y, t, 2);

    /* 2. 拟合三次 */
    double A, B, C, D;
    fitCubic(a, c, b, A, B, C, D);
    log(QString("锥导三次系数: y = %1·x³ + %2·x² + %3·x + %4")
        .arg(A).arg(B).arg(C).arg(D));

    /* 3. 均匀采样 50 点并写入 */
    QTextStream out(&file);
    out << "VARIABLES = x,y,z\n";
    int n = 50;
    for (int i = 0; i < n; ++i) {
        double s = i / double(n - 1);
        double x = a.x + (b.x - a.x) * s;
        double coeff[4] = { A,B,C,D };          // 先构造数组
        double y = cubicEval(coeff, x);
        out << "-1.0  " << qSetRealNumberPrecision(9) << x << " " << y << "\n";
    }
    file.close();
    log("✅ 锥导 fct.dat 已生成：" + path);
}

/* ---------- 2. 三点计算 ---------- */
auto GenerativeDesignWidget::paramsToPoints(double a_y, double b_y, double t, int idx) -> Point
{
    Point a{ 0.0, a_y };
    double b_x = qSqrt(qMax(0.0, 1.0 - b_y * b_y)); // 第四象限
    Point b{ b_x, b_y };
    if (idx == 0) return a;
    if (idx == 2) return b;
    /* c 点 */
    return { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
}

/* ---------- 3. 三次拟合 ---------- */
void GenerativeDesignWidget::fitCubic(const Point& a, const Point& c, const Point& b,
    double& A, double& B, double& C, double& D)
{
    D = a.y;
    C = 0.0; // y'(0)=0
    double x1 = c.x, y1 = c.y;
    double x2 = b.x, y2 = b.y;
    double det = x1 * x1 * x1 * x2 * x2 - x2 * x2 * x2 * x1 * x1;
    if (qFabs(det) < 1e-12) {
        B = (y2 - D) / (x2 * x2);
        A = 0.0;
    }
    else {
        A = ((y1 - D) * x2 * x2 - (y2 - D) * x1 * x1) / det;
        B = ((y2 - D) * x1 * x1 * x1 - (y1 - D) * x2 * x2 * x2) / det;
    }
}

/* ---------- 4. 多项式求值 ---------- */
double GenerativeDesignWidget::cubicEval(const double coeffs[4], double x)
{
    return ((coeffs[0] * x + coeffs[1]) * x + coeffs[2]) * x + coeffs[3];
}