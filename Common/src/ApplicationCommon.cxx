#include <stdlib.h> // 包含标准库头文件，提供通用工具函数

#include "ApplicationCommon.h" // 包含应用程序公共头文件
#include "DesignAnalysisDialog.h"
#include "GenerativeDesignWidget.h"
#include "DocumentCommon.h" // 包含文档类的定义
#include "View.h" // 包含视图类的定义

#include <Standard_WarningsDisable.hxx>
#include <TopoDS_Shape.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <OSD_Environment.hxx>
#include <Standard_ConstructionError.hxx>
#include <Standard_Type.hxx>


#include "WRPointCloudReader.h"

#include <QFrame>
#include <QVBoxLayout>
#include <QMenuBar>
#include <QStatusBar>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMessageBox>
#include <QApplication>
#include <QSignalMapper>
#include <QFont>
#include <QFontDatabase>
#include <QDebug>
#include <QFileDialog>
#include <QDateTime>
#include <QDebug>

#include <BRepBuilderAPI_Transform.hxx>
#include <gp_Trsf.hxx>
#include <BRepAlgoAPI_Fuse.hxx>


static TopoDS_Shape mirrorShape(const TopoDS_Shape& input)
{
    // 创建 XZ 平面镜像变换（Y -> -Y）
    gp_Trsf mirror;
    mirror.SetMirror(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(0, 1, 0))); // XZ 平面

    BRepBuilderAPI_Transform transform(input, mirror, Standard_True);
    TopoDS_Shape mirrored = transform.Shape();

    // 合并原形状和镜像
    BRepAlgoAPI_Fuse fuse(input, mirrored);
    if (fuse.IsDone())
        return fuse.Shape();
    else
        return input; // 失败则返回原形状
}


// 定义静态指针，用于全局访问应用程序窗口和MDI工作区
static ApplicationCommonWindow* stApp = 0;
static QMdiArea* stWs = 0;

// 构造函数，初始化应用程序窗口
ApplicationCommonWindow::ApplicationCommonWindow()
    : QMainWindow(0),  // 初始化基类QMainWindow，无父窗口
    myNbDocuments(0),  // 初始化文档数量为0
    myIsDocuments(false),  // 初始化是否有文档打开的标志为false
    myStdToolBar(0),  // 初始化标准工具栏指针为0
    myCasCadeBar(0),  // 初始化级联工具栏指针为0
    myFilePopup(0),  // 初始化文件弹出菜单指针为0
    myWindowPopup(0),  // 初始化窗口弹出菜单指针为0
    myFileSeparator(NULL)  // 初始化文件分隔符指针为空
{
    stApp = this; // 设置全局应用程序窗口指针

    //// create and define the central widget
    //QFrame* vb = new QFrame( this ); // 创建QFrame作为中心部件

    //QVBoxLayout *layout = new QVBoxLayout( vb ); // 创建垂直布局
    //layout->setMargin( 0 ); // 设置布局边距为0

    //vb->setFrameStyle( QFrame::StyledPanel | QFrame::Sunken ); // 设置框架样式
    //stWs = new QMdiArea( vb ); // 在中心部件中创建MDI工作区
    //layout->addWidget( stWs ); // 将MDI工作区添加到布局
    //setCentralWidget( vb ); // 设置中心部件

    /* ---------- 中央分割框架 ---------- */
    QFrame* vb = new QFrame(this);
    vb->setFrameStyle(QFrame::StyledPanel | QFrame::Sunken);
    QHBoxLayout* hb = new QHBoxLayout(vb);
    hb->setMargin(0);
    hb->setSpacing(2);

    ///* 左侧：DesignAnalysisDialog 固定 500 px */
    //DesignAnalysisDialog* leftPanel = new DesignAnalysisDialog(vb);
    //leftPanel->setFixedWidth(500);
    //hb->addWidget(leftPanel);
    /* 左侧：DesignAnalysisDialog 固定 500 px */
    /* 左侧：先创建两个面板，默认显示 DesignAnalysisDialog */
    myDesignPanel = new DesignAnalysisDialog(vb);

    connect(myDesignPanel, &DesignAnalysisDialog::designFinished,
        this, &ApplicationCommonWindow::onDesignFinished);
    qDebug() << "[DEBUG] designFinished 信号已连接";

    myGenerativePanel = new GenerativeDesignWidget(vb);

    connect(myGenerativePanel, &GenerativeDesignWidget::designFinished,
        this, &ApplicationCommonWindow::onGenerativeDesignFinished);


    myDesignPanel->setFixedWidth(500);
    myGenerativePanel->setFixedWidth(500);
    hb->addWidget(myDesignPanel);
    hb->addWidget(myGenerativePanel);
    myGenerativePanel->hide();          // 默认隐藏
    myCurrentLeftPanel = myDesignPanel;

    /* 右侧：MDI 占满剩余空间 */
    stWs = new QMdiArea(vb);
    hb->addWidget(stWs, 1);          // 1 = 拉伸因子
    setCentralWidget(vb);

    myDesignShape.Nullify();
    myGenerativeShape.Nullify();

    createStandardOperations();  // 创建标准操作
    createCasCadeOperations();  // 创建级联操作



    /* 启动时立即生成一个空白文档及 MDI 子窗口 */
    onNewDoc();

    statusBar()->showMessage(QObject::tr("INF_READY"), 5000); // 在状态栏显示消息
    resize(1600, 1000); // 设置窗口大小


}

// 析构函数
ApplicationCommonWindow::~ApplicationCommonWindow()
{
}

// 创建标准操作的菜单项和工具栏按钮
void ApplicationCommonWindow::createStandardOperations()
{
    QPixmap newIcon, helpIcon, closeIcon, openIcon, saveIcon, exportIcon; // 创建图标变量

    QPixmap designIcon, analysisIcon, designanalysisIcon, showIcon, generateIcon; // 创建图标变量

    QString dir = getResourceDir() + QString("/"); // 获取资源目录路径

    // 加载图标
    newIcon = QPixmap(dir + "new");
    helpIcon = QPixmap(dir + "help");
    closeIcon = QPixmap(dir + "close");
    openIcon = QPixmap(dir + "open");
    saveIcon = QPixmap(dir + "saveas");
    exportIcon = QPixmap(dir + "export");

    designIcon = QPixmap(dir + "design"); 
    analysisIcon = QPixmap(dir + "analysis");
    designanalysisIcon = QPixmap(dir + "designanalysis");
    showIcon = QPixmap(dir + "show");
    generateIcon = QPixmap(dir + "generate");

    // 统一缩小到 50 %
    auto shrink = [](QPixmap& px) {
        if (!px.isNull())
            px = px.scaled(px.size() / 12, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        };
    shrink(newIcon);
    shrink(helpIcon);
    shrink(closeIcon);
    shrink(openIcon);
    shrink(saveIcon);
    shrink(exportIcon);
    shrink(designIcon);
    shrink(analysisIcon);
    shrink(designanalysisIcon);
    shrink(showIcon);
    shrink(generateIcon);

    /*qDebug() << "newIcon:" << dir + QObject::tr("ICON_NEW") << newIcon.isNull();
    qDebug() << "helpIcon:" << dir + QObject::tr("ICON_HELP") << helpIcon.isNull();
    qDebug() << "closeIcon:" << dir + QObject::tr("ICON_CLOSE") << closeIcon.isNull();
    qDebug() << "openIcon:" << dir + "open.png" << openIcon.isNull();
    qDebug() << "saveIcon:" << dir + "save.png" << saveIcon.isNull();
    qDebug() << "exportIcon:" << dir + "export.png" << exportIcon.isNull();*/


    // 定义动作变量
    QAction* fileNewAction, * fileCloseAction, * filePrefUseVBOAction,
        * fileOpenAction, * fileSaveAction, * fileExportAction,
        * fileQuitAction,
        * design1Action, * design2Action,
        * viewToolAction, * viewStatusAction, * helpAboutAction;

 
    // 创建对称动作
    myMirrorAction = new QAction(QStringLiteral("对称 (Mirror)"), this);
    myMirrorAction->setToolTip(QStringLiteral("沿 XZ 平面对称生成完整乘波体"));
    myMirrorAction->setStatusTip(QStringLiteral("沿 XZ 平面对称生成完整乘波体"));
    connect(myMirrorAction, &QAction::triggered, this, &ApplicationCommonWindow::onMirrorShape);

    // ::创建打开动作
    fileOpenAction = new QAction(openIcon, QStringLiteral("打开 (Open)"), this);
    //fileOpenAction->setToolTip(QObject::tr("TBR_OPEN"));
    //fileOpenAction->setStatusTip(QObject::tr("TBR_OPEN"));
    //fileOpenAction->setShortcut(QObject::tr("CTRL+O"));
    //connect(fileOpenAction, &QAction::triggered, this, &ApplicationCommonWindow::onFileOpen);
    //myStdActions.insert(FileOpenId, fileOpenAction);

    // ::创建保存动作
    fileSaveAction = new QAction(saveIcon, QStringLiteral("保存 (Save)"), this);
    //fileSaveAction->setToolTip(QObject::tr("TBR_SAVE"));
    //fileSaveAction->setStatusTip(QObject::tr("TBR_SAVE"));
    //fileSaveAction->setShortcut(QObject::tr("CTRL+S"));
    //connect(fileSaveAction, &QAction::triggered, this, &ApplicationCommonWindow::onFileSave);
    //myStdActions.insert(FileSaveId, fileSaveAction);

    // ::创建另存动作
    fileExportAction = new QAction(exportIcon, QStringLiteral("另存 (SaveAs)"), this);
    //fileExportAction->setToolTip(QObject::tr("TBR_EXPORT"));
    //fileExportAction->setStatusTip(QObject::tr("TBR_EXPORT"));
    //fileExportAction->setShortcut(QObject::tr("CTRL+E"));
    //connect(fileExportAction, &QAction::triggered, this, &ApplicationCommonWindow::onFileSaveAs);
    //myStdActions.insert(FileExportId, fileExportAction);


    // 创建关闭动作
    fileCloseAction = new QAction(closeIcon, QStringLiteral("关闭 (Close)"), this);
    /*fileCloseAction->setToolTip(QObject::tr("TBR_CLOSE"));
    fileCloseAction->setStatusTip(QObject::tr("TBR_CLOSE"));
    fileCloseAction->setShortcut(QObject::tr("CTRL+W"));*/
    connect(fileCloseAction, SIGNAL(triggered()), this, SLOT(onCloseWindow()));
    myStdActions.insert(FileCloseId, fileCloseAction);

    // 创建使用VBO动作
    filePrefUseVBOAction = new QAction(QObject::tr("MNU_USE_VBO"), this);
    filePrefUseVBOAction->setToolTip(QStringLiteral("Use VBO"));
    filePrefUseVBOAction->setStatusTip(QStringLiteral("Use VBO"));
    filePrefUseVBOAction->setCheckable(true);
    filePrefUseVBOAction->setChecked(true);
    connect(filePrefUseVBOAction, SIGNAL(triggered()), this, SLOT(onUseVBO()));
    myStdActions.insert(FilePrefUseVBOId, filePrefUseVBOAction);

    // 创建退出动作
    fileQuitAction = new QAction(closeIcon, QStringLiteral("退出 (Quit)"), this);
    fileQuitAction->setToolTip(QStringLiteral("退出 (Quit)"));
    fileQuitAction->setStatusTip(QStringLiteral("退出 (Quit)"));
    fileQuitAction->setShortcut(QObject::tr("CTRL+Q"));
    connect(fileQuitAction, SIGNAL(triggered()), qApp, SLOT(closeAllWindows()));
    myStdActions.insert(FileQuitId, fileQuitAction);

    // 创建新建动作
    fileNewAction = new QAction(newIcon, QStringLiteral("新建 (New)"), this);
    fileNewAction->setToolTip(QStringLiteral("新建 (New)"));
    fileNewAction->setStatusTip(QStringLiteral("新建 (New)"));
    fileNewAction->setShortcut(QObject::tr("CTRL+N"));
    //connect(fileNewAction, SIGNAL(triggered()), this, SLOT(onNewDoc()));
    connect(fileNewAction, &QAction::triggered, this, &ApplicationCommonWindow::onFileNew);
    myStdActions.insert(FileNewId, fileNewAction);

    /* =====  新增 5 个动作  ===== */
    myDesignAction = new QAction(designIcon, QStringLiteral("设计 (Design)"), this);
    myDesignAction->setToolTip(QStringLiteral("设计 (Design)"));
    myDesignAction->setStatusTip(QStringLiteral("设计 (Design)"));
    myDesignAction->setShortcut(QObject::tr("CTRL+D"));
    /*connect(myDesignAction, &QAction::triggered,
        myDesignPanel, &DesignAnalysisDialog::onDesign);*/
        // 以 myDesignAction 为例
    connect(myDesignAction, &QAction::triggered, this, [this]() {
        if (qobject_cast<DesignAnalysisDialog*>(myCurrentLeftPanel))
            myDesignPanel->onDesign();
        else
            myGenerativePanel->onDesign();
        });
    myStdActions.insert(DesignId, myDesignAction);

    myAnalysisAction = new QAction(analysisIcon, QStringLiteral("分析 (Analysis)"), this);
    myAnalysisAction->setToolTip(QStringLiteral("分析 (Analysis)"));
    myAnalysisAction->setStatusTip(QStringLiteral("分析 (Analysis)"));
    myAnalysisAction->setShortcut(QObject::tr("CTRL+A"));
    connect(myAnalysisAction, &QAction::triggered,
        myDesignPanel, &DesignAnalysisDialog::onAnalysis);
    myStdActions.insert(AnalysisId, myAnalysisAction);

    myDesignAnalysisAction = new QAction(designanalysisIcon, QStringLiteral("设计与分析 (Design and Analysis)"), this);
    myDesignAnalysisAction->setToolTip(QStringLiteral("设计与分析 (Design and Analysis)"));
    myDesignAnalysisAction->setStatusTip(QStringLiteral("设计与分析 (Design and Analysis)"));
    myDesignAnalysisAction->setShortcut(QObject::tr("CTRL+Shift+D"));
    // 一次性连接两个槽函数
    //connect(myDesignAnalysisAction, &QAction::triggered, this, [this]() {
    //    myDesignPanel->onDesign();   // 先设计
    //    myDesignPanel->onAnalysis(); // 后立即分析
    //    });
    // ApplicationCommon.cxx 里原来一次性连两个槽的地方改成：
    connect(myDesignAnalysisAction, &QAction::triggered, this, [this]() {
        myDesignPanel->setAutoAnalysisAfterDesign(true);   // ① 设标志
        myDesignPanel->onDesign();                         // ② 只启动设计
        });

    myGenerateAction = new QAction(generateIcon, QStringLiteral("生成 (Generate)"), this);
    myGenerateAction->setToolTip(QStringLiteral("生成 (Generate)"));
    myGenerateAction->setStatusTip(QStringLiteral("生成 (Generate)"));
    myGenerateAction->setShortcut(QObject::tr("CTRL+G"));
    connect(myGenerateAction, &QAction::triggered, this, [this]() {
        myGenerativePanel->onDesign(); 
        });

    myStdActions.insert(DesignAnalysisId, myDesignAnalysisAction);


    myExportGeomAction = new QAction(exportIcon, QStringLiteral("导出 (Export)"), this);
    myExportGeomAction->setToolTip(QStringLiteral("导出 (Export)"));
    myExportGeomAction->setStatusTip(QStringLiteral("导出 (Export)"));
    myExportGeomAction->setShortcut(QObject::tr("CTRL+E"));
    /*connect(myExportGeomAction, &QAction::triggered,
        myDesignPanel, &DesignAnalysisDialog::onExportGeometry);*/
    connect(myExportGeomAction, &QAction::triggered,
        this, &ApplicationCommonWindow::onFileExport);
    myStdActions.insert(ExportGeomId, myExportGeomAction);

    mySaveCaseAction = new QAction(saveIcon, QStringLiteral("保存 (Save)"), this);
    mySaveCaseAction->setToolTip(QStringLiteral("保存 (Save)"));
    mySaveCaseAction->setStatusTip(QStringLiteral("保存 (Save)"));
    mySaveCaseAction->setShortcut(QObject::tr("CTRL+S"));
    connect(mySaveCaseAction, &QAction::triggered,
        myDesignPanel, &DesignAnalysisDialog::onSaveXml);
    myStdActions.insert(SaveCaseId, mySaveCaseAction);

    myLoadCaseAction = new QAction(openIcon, QStringLiteral("加载 (Load)"), this);
    myLoadCaseAction->setToolTip(QStringLiteral("加载 (Load)"));
    myLoadCaseAction->setStatusTip(QStringLiteral("加载 (Load)"));
    myLoadCaseAction->setShortcut(QObject::tr("CTRL+L"));
    connect(myLoadCaseAction, &QAction::triggered,
        myDesignPanel, &DesignAnalysisDialog::onLoadXml);
    myStdActions.insert(LoadCaseId, myLoadCaseAction);


    // ::创建设计工具栏动作
    //design1Action = new QAction(QStringLiteral("设计与气动分析 (Design and Aerodynamic Analysis)"), this);
    design1Action = new QAction(showIcon, QStringLiteral("界面展示 (​​Interface Display​)"), this);
    //design1Action->setToolTip(QObject::tr("TBR_QUIT"));""
    //design1Action->setStatusTip(QStringLiteral("设计与气动分析 (Design and Aerodynamic Analysis)"));
    design1Action->setStatusTip(QStringLiteral("界面展示 (​​Interface Display​)"));
    design1Action->setShortcut(QObject::tr("CTRL+1"));
    connect(design1Action, SIGNAL(triggered()), this, SLOT(onOpenDesignAnalysisDialog()));
    myStdActions.insert(Design1Id, design1Action);

    //design2Action = new QAction(QStringLiteral("生成式设计 (Generative Design)"), this);
    design2Action = new QAction(showIcon, QStringLiteral("界面展示 (​​Interface Display​)"), this);
    //design2Action->setToolTip(QObject::tr("TBR_QUIT"));
    //design2Action->setStatusTip(QStringLiteral("生成式设计 (Generative Design)"));
    design2Action->setStatusTip(QStringLiteral("界面展示 (​​Interface Display​)"));
    design2Action->setShortcut(QObject::tr("CTRL+2"));
    //connect(design2Action, SIGNAL(triggered()), qApp, SLOT(closeAllWindows()));
    connect(design2Action, &QAction::triggered, this, &ApplicationCommonWindow::onOpenGenerativeDesignDialog);
    myStdActions.insert(Design2Id, design2Action);



    // 创建视图工具栏动作
    viewToolAction = new QAction(QStringLiteral("视图工具栏 (Toolbar)"), this);
    viewToolAction->setToolTip(QObject::tr("TBR_TOOL_BAR"));
    viewToolAction->setStatusTip(QStringLiteral("视图工具栏 (Toolbar)"));
    viewToolAction->setShortcut(QObject::tr("F2"));
    connect(viewToolAction, SIGNAL(triggered()), this, SLOT(onViewToolBar()));
    viewToolAction->setCheckable(true);
    viewToolAction->setChecked(true);
    myStdActions.insert(ViewToolId, viewToolAction);

    // 创建视图状态栏动作
    viewStatusAction = new QAction(QStringLiteral("视图状态栏 (Statusbar)"), this);
    viewStatusAction->setToolTip(QObject::tr("TBR_STATUS_BAR"));
    viewStatusAction->setStatusTip(QStringLiteral("视图状态栏 (Statusbar)"));
    viewStatusAction->setShortcut(QObject::tr("F3"));
    connect(viewStatusAction, SIGNAL(triggered()), this, SLOT(onViewStatusBar()));
    viewStatusAction->setCheckable(true);
    viewStatusAction->setChecked(true);
    myStdActions.insert(ViewStatusId, viewStatusAction);

    // 创建关于动作
    helpAboutAction = new QAction(helpIcon, QStringLiteral("关于 (About)"), this);
    helpAboutAction->setToolTip(QObject::tr("TBR_ABOUT"));
    helpAboutAction->setStatusTip(QStringLiteral("关于 (About)"));
    helpAboutAction->setShortcut(QObject::tr("F1"));
    connect(helpAboutAction, SIGNAL(triggered()), this, SLOT(onAbout()));
    myStdActions.insert(HelpAboutId, helpAboutAction);

    // create preferences menu 偏好菜单
    QMenu* aPrefMenu = new QMenu(QStringLiteral("偏好 (Preferences)"));
    aPrefMenu->addAction(filePrefUseVBOAction);

    // populate a menu with all actions 填充菜单
    myFilePopup = new QMenu(this);
    myFilePopup = menuBar()->addMenu(QStringLiteral("文件 (File)"));
    myFilePopup->addAction(fileNewAction);
    /*myFilePopup->addAction(fileOpenAction);
    myFilePopup->addAction(fileSaveAction);
    myFilePopup->addAction(fileExportAction);
    myFilePopup->addAction(fileCloseAction);*/

    /*myFilePopup->addAction(myDesignAction); 
    myFilePopup->addAction(myAnalysisAction);
    myFilePopup->addAction(myDesignAnalysisAction);*/
    myFilePopup->addAction(myLoadCaseAction);
    myFilePopup->addAction(myExportGeomAction);
    myFilePopup->addAction(mySaveCaseAction);
    
    myFileSeparator = myFilePopup->addSeparator();
    myFilePopup->addMenu(aPrefMenu);
    myFileSeparator = myFilePopup->addSeparator();
    myFilePopup->addAction(fileQuitAction);

    //// add a design menu 设计菜单
    //QMenu* design = new QMenu(this);

    //design = menuBar()->addMenu(QStringLiteral("设计与分析 (Design and Analysis)"));
    //design->addAction(design1Action);
    //design->addAction(design2Action);

    // add a design menu 设计与分析
    QMenu* designMenu = menuBar()->addMenu(QStringLiteral("设计与分析 (Design and Analysis)"));

    // 子菜单：设计与气动分析
    QMenu* daSubMenu1 = new QMenu(QStringLiteral("设计与气动分析 (Design and Aerodynamic Analysis)"), this);
    daSubMenu1->addAction(design1Action);
    daSubMenu1->addAction(myDesignAction);
    daSubMenu1->addAction(myAnalysisAction);
    daSubMenu1->addAction(myDesignAnalysisAction);

    // 子菜单：生成式设计
    QMenu* daSubMenu2 = new QMenu(QStringLiteral("生成式设计 (Generative Design)"), this);
    daSubMenu2->addAction(design2Action);
    daSubMenu2->addAction(myGenerateAction);

    designMenu->addMenu(daSubMenu1);               // 把子菜单挂到主菜单
    designMenu->addSeparator();
    designMenu->addMenu(daSubMenu2);
    //designMenu->addAction(design1Action); 
    //designMenu->addAction(design2Action);

    // add a view menu 视图菜单
    QMenu* view = new QMenu(this);

    view = menuBar()->addMenu(QStringLiteral("视图 (View)"));
    view->addAction(viewToolAction);
    view->addAction(viewStatusAction);
    view->addSeparator();
    view->addAction(myMirrorAction);  // ✅ 添加对称菜单项

    // add a help menu 帮助菜单
    QMenu* help = new QMenu(this);
    menuBar()->addSeparator();
    help = menuBar()->addMenu(QStringLiteral("帮助 (Help)"));
    help->addAction(helpAboutAction);

    // populate a tool bar with some actions 工具栏
    myStdToolBar = addToolBar(tr("File Operations"));
    myStdToolBar->addAction(fileNewAction);
    myStdToolBar->addAction(myDesignAction);
    myStdToolBar->addAction(myAnalysisAction);
    myStdToolBar->addAction(myDesignAnalysisAction);
    myStdToolBar->addAction(myExportGeomAction);
    myStdToolBar->addAction(mySaveCaseAction);
    myStdToolBar->addAction(myLoadCaseAction);
    myStdToolBar->addAction(helpAboutAction);

    myStdActions.at(FileCloseId)->setEnabled(myDocuments.count() > 0);

    myStdActions.at(FilePrefUseVBOId)->setEnabled(true);
}

// 创建级联操作的工具栏按钮
void ApplicationCommonWindow::createCasCadeOperations()
{
    createWindowPopup(); // 创建窗口操作的弹出菜单

    // populate a tool bar with some actions 添加工具栏
    myCasCadeBar = addToolBar(tr("Shape Operations"));

    QString dir = ApplicationCommonWindow::getResourceDir() + QString("/"); // 获取资源目录路径
    QAction* a; // 定义动作指针

    // 创建线框工具动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_TOOL_WIRE")), QObject::tr("MNU_TOOL_WIRE"), this);
    a->setToolTip(QObject::tr("TBR_TOOL_WIRE")); // 设置工具提示
    a->setStatusTip(QObject::tr("TBR_TOOL_WIRE")); // 设置状态提示
    connect(a, SIGNAL(triggered()), this, SLOT(onToolAction())); // 连接信号槽
    myToolActions.insert(ToolWireframeId, a); // 插入工具动作映射

    // 创建阴影工具动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_TOOL_SHAD")), QObject::tr("MNU_TOOL_SHAD"), this);
    a->setToolTip(QObject::tr("TBR_TOOL_SHAD"));
    a->setStatusTip(QObject::tr("TBR_TOOL_SHAD"));
    connect(a, SIGNAL(triggered()), this, SLOT(onToolAction()));
    myToolActions.insert(ToolShadingId, a);

    // 创建颜色工具动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_TOOL_COLOR")), QObject::tr("MNU_TOOL_COLOR"), this);
    a->setToolTip(QObject::tr("TBR_TOOL_COLOR"));
    a->setStatusTip(QObject::tr("TBR_TOOL_COLOR"));
    connect(a, SIGNAL(triggered()), this, SLOT(onToolAction()));
    myToolActions.insert(ToolColorId, a);

    // 创建材质工具动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_TOOL_MATER")), QObject::tr("MNU_TOOL_MATER"), this);
    a->setToolTip(QObject::tr("TBR_TOOL_MATER"));
    a->setStatusTip(QObject::tr("TBR_TOOL_MATER"));
    connect(a, SIGNAL(triggered()), this, SLOT(onToolAction()));
    myToolActions.insert(ToolMaterialId, a);

    // 创建透明度工具动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_TOOL_TRANS")), QObject::tr("MNU_TOOL_TRANS"), this);
    a->setToolTip(QObject::tr("TBR_TOOL_TRANS"));
    a->setStatusTip(QObject::tr("TBR_TOOL_TRANS"));
    connect(a, SIGNAL(triggered()), this, SLOT(onToolAction()));
    myToolActions.insert(ToolTransparencyId, a);

    // 创建删除工具动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_TOOL_DEL")), QObject::tr("MNU_TOOL_DEL"), this);
    a->setToolTip(QObject::tr("TBR_TOOL_DEL"));
    a->setStatusTip(QObject::tr("TBR_TOOL_DEL"));
    connect(a, SIGNAL(triggered()), this, SLOT(onToolAction()));
    myToolActions.insert(ToolDeleteId, a);

    QSignalMapper* sm = new QSignalMapper(this); // 创建信号映射器
    connect(sm, SIGNAL(mapped(int)), this, SLOT(onSetMaterial(int))); // 连接信号槽

    a = new QAction(QObject::tr("MNU_BRASS"), this); // 创建材质动作
    a->setToolTip(QObject::tr("TBR_BRASS"));
    a->setStatusTip(QObject::tr("TBR_BRASS"));
    sm->setMapping(a, (int)Graphic3d_NOM_BRASS); // 设置材质映射
    connect(a, SIGNAL(triggered()), sm, SLOT(map())); // 连接信号槽
    myMaterialActions.insert(Graphic3d_NOM_BRASS, a);

    // 为其他材质创建动作
    a = new QAction(QObject::tr("MNU_BRONZE"), this);
    a->setToolTip(QObject::tr("TBR_BRONZE"));
    a->setStatusTip(QObject::tr("TBR_BRONZE"));
    sm->setMapping(a, (int)Graphic3d_NOM_BRONZE);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_BRONZE, a);

    a = new QAction(QObject::tr("MNU_COPPER"), this);
    a->setToolTip(QObject::tr("TBR_COPPER"));
    a->setStatusTip(QObject::tr("TBR_COPER"));
    sm->setMapping(a, (int)Graphic3d_NOM_COPPER);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_COPPER, a);

    a = new QAction(QObject::tr("MNU_GOLD"), this);
    a->setToolTip(QObject::tr("TBR_GOLD"));
    a->setStatusTip(QObject::tr("TBR_GOLD"));
    sm->setMapping(a, (int)Graphic3d_NOM_GOLD);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_GOLD, a);

    a = new QAction(QObject::tr("MNU_PEWTER"), this);
    a->setToolTip(QObject::tr("TBR_PEWTER"));
    a->setStatusTip(QObject::tr("TBR_PEWTER"));
    sm->setMapping(a, (int)Graphic3d_NOM_PEWTER);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_PEWTER, a);

    a = new QAction(QObject::tr("MNU_PLASTER"), this);
    a->setToolTip(QObject::tr("TBR_PLASTER"));
    a->setStatusTip(QObject::tr("TBR_PLASTER"));
    sm->setMapping(a, (int)Graphic3d_NOM_PLASTER);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_PLASTER, a);

    a = new QAction(QObject::tr("MNU_PLASTIC"), this);
    a->setToolTip(QObject::tr("TBR_PLASTIC"));
    a->setStatusTip(QObject::tr("TBR_PLASTIC"));
    sm->setMapping(a, (int)Graphic3d_NOM_PLASTIC);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_PLASTIC, a);

    a = new QAction(QObject::tr("MNU_SILVER"), this);
    a->setToolTip(QObject::tr("TBR_SILVER"));
    a->setStatusTip(QObject::tr("TBR_SILVER"));
    sm->setMapping(a, (int)Graphic3d_NOM_SILVER);
    connect(a, SIGNAL(triggered()), sm, SLOT(map()));
    myMaterialActions.insert(Graphic3d_NOM_SILVER, a);


    // 遍历工具动作列表
    for (int i = 0; i < myToolActions.size(); i++)
        // 添加动作到工具栏
        myCasCadeBar->addAction(myToolActions.at(i));
    //myCasCadeBar->hide();// 隐藏工具栏
}

// 获取工具动作列表
QList<QAction*>* ApplicationCommonWindow::getToolActions()
{
    return &myToolActions; // 返回工具动作列表的引用
}

// 获取材质动作列表
QList<QAction*>* ApplicationCommonWindow::getMaterialActions()
{
    return &myMaterialActions; // 返回材质动作列表的引用
}

// 创建窗口操作的弹出菜单
void ApplicationCommonWindow::createWindowPopup()
{
    if (!myWindowPopup) // 如果窗口弹出菜单不存在
    {
        myWindowPopup = new QMenu(QObject::tr("MNU_WINDOW"), this); // 创建新的弹出菜单
        connect(myWindowPopup, SIGNAL(aboutToShow()), // 连接aboutToShow信号
            this, SLOT(windowsMenuAboutToShow())); // 到windowsMenuAboutToShow槽
    }
}

// 当窗口菜单即将显示时，更新菜单项
void ApplicationCommonWindow::windowsMenuAboutToShow()
{
    myWindowPopup->clear(); // 清空弹出菜单
    QAction* a; // 定义动作指针

    QString dir = getResourceDir() + QString("/"); // 获取资源目录路径

    // 创建新建3D视图动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_WINDOW_NEW3D")), QObject::tr("MNU_WINDOW_NEW3D"), this);
    a->setToolTip(QObject::tr("TBR_WINDOW_NEW3D"));
    a->setStatusTip(QObject::tr("TBR_WINDOW_NEW3D"));
    connect(a, SIGNAL(triggered()), this, SLOT(onCreateNewView()));
    myWindowPopup->addAction(a);

    // 创建级联窗口动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_WINDOW_CASCADE")), QObject::tr("MNU_WINDOW_CASCADE"), this);
    a->setToolTip(QObject::tr("TBR_WINDOW_CASCADE"));
    a->setStatusTip(QObject::tr("TBR_WINDOW_CASCADE"));
    connect(a, SIGNAL(triggered()), stWs, SLOT(cascade()));
    myWindowPopup->addAction(a);

    // 创建平铺窗口动作
    a = new QAction(QPixmap(dir + QObject::tr("ICON_WINDOW_TILE")), QObject::tr("MNU_WINDOW_TILE"), this);
    a->setToolTip(QObject::tr("TBR_WINDOW_TILE"));
    a->setStatusTip(QObject::tr("TBR_WINDOW_TILE"));
    connect(a, SIGNAL(triggered()), stWs, SLOT(tile()));
    myWindowPopup->addAction(a);

    myWindowPopup->addSeparator();// 添加分隔符

    QList<QMdiSubWindow*> windows = stWs->subWindowList(); // 获取所有子窗口列表

    // 遍历子窗口
    for (int i = 0; i < windows.count(); ++i)
    {
        // 创建动作
        QAction* aAction = new QAction(windows.at(i)->windowTitle(), this);
        aAction->setCheckable(true); // 设置为可检查
        aAction->setData(i); // 设置数据
        myWindowPopup->addAction(aAction); // 添加到弹出菜单
        // 连接信号槽
        connect(aAction, SIGNAL(toggled(bool)), this, SLOT(windowsMenuActivated(bool)));
        // 设置选中状态
        aAction->setChecked(stWs->activeSubWindow() == windows.at(i));
    }
}

// 窗口菜单项激活时的处理
void ApplicationCommonWindow::windowsMenuActivated(bool checked)
{
    QAction* aSender = qobject_cast<QAction*>(sender()); // 获取发送动作
    if (!aSender) // 如果动作为空
        return;
    // 获取子窗口
    QWidget* w = stWs->subWindowList().at(aSender->data().toInt());
    // 如果子窗口存在且被选中
    if (w && checked)
        w->setFocus();// 设置焦点
}

// 获取MDI工作区
QMdiArea* ApplicationCommonWindow::getWorkspace()
{
    return stWs;  // 返回MDI工作区指针
}

// 获取应用程序窗口实例
ApplicationCommonWindow* ApplicationCommonWindow::getApplication()
{
    return stApp;  // 返回应用程序窗口指针
}

// 更新文件动作状态
void ApplicationCommonWindow::updateFileActions()
{
    if (!myDocuments.isEmpty()) // 如果有文档打开
    {
        if (myCasCadeBar)               // 工具栏已创建再隐藏
            myCasCadeBar->hide();
        if (myWindowPopup &&            // 菜单已插入再移除
            menuBar()->actions().contains(myWindowPopup->menuAction()))
            menuBar()->removeAction(myWindowPopup->menuAction());
        myIsDocuments = false;
        return;
    }

    if (!myIsDocuments) // 如果没有文档打开
    {

        myIsDocuments = true;
        if (myCasCadeBar)
            myCasCadeBar->show();

        QAction* before = nullptr;
        for (QAction* a : menuBar()->actions())
            if (a->text() == QObject::tr("MNU_HELP")) { before = a; break; }

        if (before && myWindowPopup)
            menuBar()->insertMenu(before, myWindowPopup);

        QAction* fileQuitAction = NULL; // 定义退出动作指针
        QAction* windowAction = NULL; // 定义窗口动作指针
        QList<QAction*> aListActions = myFilePopup->actions(); // 获取文件菜单动作列表
        for (int i = 0; i < aListActions.size(); i++) // 遍历动作列表
        {
            if (aListActions.at(i)->text() == QObject::tr("MNU_QUIT")) // 查找退出动作
            {
                fileQuitAction = aListActions.at(i); // 获取退出动作
                break;
            }
        }

        if (!fileQuitAction) // 如果没有退出动作
            return;

        myIsDocuments = true; // 设置有文档打开标志
        myCasCadeBar->show(); // 显示级联工具栏

        QList<QAction*> aListMenuActions = menuBar()->actions(); // 获取菜单栏动作列表
        for (int i = 0; i < aListMenuActions.size(); i++) // 遍历动作列表
        {
            if (aListMenuActions.at(i)->text() == QObject::tr("MNU_HELP")) // 查找帮助菜单
            {
                windowAction = aListMenuActions.at(i); // 获取帮助菜单
                break;
            }
        }

        if (!windowAction) // 如果没有帮助菜单
            return;

        menuBar()->insertMenu(windowAction, myWindowPopup); // 插入窗口菜单
    }
    else
    {
        myIsDocuments = false; // 设置没有文档打开标志
        myCasCadeBar->hide();  // 隐藏级联工具栏
        menuBar()->removeAction(myWindowPopup->menuAction()); // 移除窗口菜单
    }
}

DocumentCommon* ApplicationCommonWindow::createNewDocument() // 创建新文档
{
    return new DocumentCommon(++myNbDocuments, this);  // 创建并返回新文档
}

int& ApplicationCommonWindow::getNbDocument() // 获取文档数量引用
{
    return myNbDocuments; // 返回文档数量引用
}

DocumentCommon* ApplicationCommonWindow::onNewDoc() // 新建文档槽函数
{
    updateFileActions(); // 更新文件动作

    DocumentCommon* aDoc = createNewDocument();  // 创建新文档
    aDoc->onCreateNewView();  // 创建新视图
    /* 让子窗口无边框、最大化填满右侧 */
    QMdiSubWindow* sw = stWs->currentSubWindow();
    if (sw)
    {
        sw->setWindowFlags(Qt::FramelessWindowHint); // 去掉标题栏
        sw->showMaximized();                         // 占满工作区
    }
    onSelectionChanged();  // 选择改变

    connect(aDoc, SIGNAL(sendCloseDocument(DocumentCommon*)), // 连接关闭文档信号
        this, SLOT(onCloseDocument(DocumentCommon*)));
    connect(stWs, SIGNAL(windowActivated(QWidget*)),  // 连接窗口激活信号
        this, SLOT(onWindowActivated(QWidget*)));
    connect(aDoc, SIGNAL(selectionChanged()),  // 连接选择改变信号
        this, SLOT(onSelectionChanged()));

    myDocuments.append(aDoc); // 添加文档到列表
    myStdActions.at(FileCloseId)->setEnabled(myDocuments.count() > 0); // 启用关闭动作

    return aDoc;  // 返回新文档
}

// 关闭窗口槽函数
void ApplicationCommonWindow::onCloseWindow()
{
    stWs->activeSubWindow()->close(); // 关闭活动子窗口
}

// 使用VBO槽函数
void ApplicationCommonWindow::onUseVBO()
{
    // 获取当前MDI窗口
    MDIWindow* aWindow = qobject_cast<MDIWindow*> (stWs->activeSubWindow()->widget());

    // 如果窗口为空
    if (NULL == aWindow)
        return;

    // 获取交互上下文
    Handle(AIS_InteractiveContext) aContextAIS = aWindow->getDocument()->getContext();

    // 如果上下文为空
    if (aContextAIS.IsNull())
        return;

    // 创建OpenGL图形驱动句柄
    Handle(OpenGl_GraphicDriver) aDriver =
        Handle(OpenGl_GraphicDriver)::DownCast(aContextAIS->CurrentViewer()->Driver());

    // 如果驱动不为空
    if (!aDriver.IsNull())
    {
        aDriver->ChangeOptions().vboDisable = Standard_True; // 禁用VBO
    }
}

// 关闭文档槽函数
void ApplicationCommonWindow::onCloseDocument(DocumentCommon* theDoc)
{
    myDocuments.removeAll(theDoc); // 从文档列表移除文档
    theDoc->removeViews(); // 移除文档视图
    delete theDoc; // 删除文档
    updateFileActions(); // 更新文件动作
    myStdActions.at(FileCloseId)->setEnabled(myDocuments.count() > 0); // 启用关闭动作
}


void ApplicationCommonWindow::onViewToolBar()
{
    bool show = myStdActions.at(ViewToolId)->isChecked();
    if (show == myStdToolBar->isVisible())
        return;
    if (show)
        myStdToolBar->show();
    else
        myStdToolBar->hide();
}

void ApplicationCommonWindow::onViewStatusBar()
{
    bool show = myStdActions.at(ViewStatusId)->isChecked();
    if (show == statusBar()->isVisible())
        return;
    if (show)
        statusBar()->show();
    else
        statusBar()->hide();
}

void ApplicationCommonWindow::onAbout()
{
    QMessageBox::information(this, QObject::tr("TIT_ABOUT"), QObject::tr("INF_ABOUT"), QObject::tr("BTN_OK"),
        QString::null, QString::null, 0, 0);
}

void ApplicationCommonWindow::onCreateNewView()
{
    MDIWindow* window = qobject_cast<MDIWindow*>(stWs->activeSubWindow()->widget());
    window->getDocument()->onCreateNewView();
    /* 以后每次“新建视图”也保持无边框填充 */
    QMdiSubWindow* sw = qobject_cast<QMdiSubWindow*>(window->parentWidget());
    if (sw)
    {
        sw->setWindowFlags(Qt::FramelessWindowHint);
        sw->showMaximized();
    }
}

void ApplicationCommonWindow::onWindowActivated(QWidget* w)
{
    if (w == NULL)
    {
        return;
    }

    MDIWindow* window = qobject_cast<MDIWindow*>(w);

    window->onWindowActivated();
}

// 工具动作槽函数
void ApplicationCommonWindow::onToolAction()
{
    QAction* sentBy = (QAction*)sender();  // 获取发送动作
    QMdiArea* ws = ApplicationCommonWindow::getWorkspace();
    DocumentCommon* doc = qobject_cast<MDIWindow*>(ws->activeSubWindow()->widget())->getDocument();

    if (sentBy == myToolActions.at(ToolWireframeId))
        doc->onWireframe();

    if (sentBy == myToolActions.at(ToolShadingId))
        doc->onShading();

    if (sentBy == myToolActions.at(ToolColorId))
        doc->onColor();

    if (sentBy == myToolActions.at(ToolMaterialId))
        doc->onMaterial();

    if (sentBy == myToolActions.at(ToolTransparencyId))
        doc->onTransparency();

    if (sentBy == myToolActions.at(ToolDeleteId))
        doc->onDelete();
}

void ApplicationCommonWindow::onSelectionChanged()
{
    QMdiArea* ws = ApplicationCommonWindow::getWorkspace();
    if (!ws) return; // ::

    QMdiSubWindow* sub = ws->activeSubWindow(); // ::
    if (!sub) return; // ::

    MDIWindow* w = qobject_cast<MDIWindow*>(sub->widget());
    if (!w) return;

    DocumentCommon* doc = w->getDocument();
    if (!doc) return;


    // DocumentCommon* doc;

    if (!qobject_cast<MDIWindow*>(ws->activeSubWindow()->widget()))
        return;

    doc = (qobject_cast<MDIWindow*>(ws->activeSubWindow()->widget()))->getDocument();
    Handle(AIS_InteractiveContext) context = doc->getContext();

    bool OneOrMoreInShading = false;
    bool OneOrMoreInWireframe = false;
    int numSel = context->NbSelected();
    if (numSel)
    {
        for (context->InitSelected(); context->MoreSelected(); context->NextSelected())
        {
            if (context->IsDisplayed(context->SelectedInteractive(), 1))
                OneOrMoreInShading = true;
            if (context->IsDisplayed(context->SelectedInteractive(), 0))
                OneOrMoreInWireframe = true;
        }
        myToolActions.at(ToolWireframeId)->setEnabled(OneOrMoreInShading);
        myToolActions.at(ToolShadingId)->setEnabled(OneOrMoreInWireframe);
        myToolActions.at(ToolColorId)->setEnabled(true);
        myToolActions.at(ToolMaterialId)->setEnabled(true);
        myToolActions.at(ToolTransparencyId)->setEnabled(OneOrMoreInShading);
        myToolActions.at(ToolDeleteId)->setEnabled(true);
    }
    else
    {
        myToolActions.at(ToolWireframeId)->setEnabled(false);
        myToolActions.at(ToolShadingId)->setEnabled(false);
        myToolActions.at(ToolColorId)->setEnabled(false);
        myToolActions.at(ToolMaterialId)->setEnabled(false);
        myToolActions.at(ToolTransparencyId)->setEnabled(false);
        myToolActions.at(ToolDeleteId)->setEnabled(false);
    }
}

void ApplicationCommonWindow::onSetMaterial(int theMaterial)
{
    QMdiArea* ws = getWorkspace();
    DocumentCommon* doc = qobject_cast<MDIWindow*>(ws->activeSubWindow()->widget())->getDocument();
    doc->onMaterial(theMaterial);
}

QString ApplicationCommonWindow::getResourceDir()
{
    static QString aResourceDir =
        QString(OSD_Environment("CSF_ResourcesDefaults").Value().ToCString());
    if (aResourceDir.isEmpty())
        aResourceDir = QString(OSD_Environment("CSF_OCCTResourcePath").Value().ToCString()) + "/samples";

    return aResourceDir;
}

void ApplicationCommonWindow::resizeEvent(QResizeEvent* e)
{
    QMainWindow::resizeEvent(e);
    statusBar()->setSizeGripEnabled(!isMaximized());
}

bool ApplicationCommonWindow::isDocument()
{
    return myIsDocuments;
}

QMenu* ApplicationCommonWindow::getFilePopup()
{
    return myFilePopup;
}

QAction* ApplicationCommonWindow::getFileSeparator()
{
    return myFileSeparator;
}

QToolBar* ApplicationCommonWindow::getCasCadeBar()
{
    return myCasCadeBar;
}

// 设计界面
//void ApplicationCommonWindow::onOpenDesignAnalysisDialog()
//{
//    DesignAnalysisDialog* sub = new DesignAnalysisDialog();
//    QMdiSubWindow* sw = qobject_cast<QMdiSubWindow*>(sub);
//    stWs->addSubWindow(sw);
//    sw->show();
//}
//void ApplicationCommonWindow::onOpenDesignAnalysisDialog()
//{
//    DesignAnalysisDialog* dlg = new DesignAnalysisDialog();   // 普通 QWidget
//    QMdiSubWindow* sw = stWs->addSubWindow(dlg);
//    switchLeftPanel(myDesignPanel);
//    sw->setAttribute(Qt::WA_DeleteOnClose);
//    sw->show();
//}

//void ApplicationCommonWindow::onFileNew()
//{
//    DesignAnalysisDialog* dlg = new DesignAnalysisDialog();
//    dlg->onDesign();               // 直接触发“设计(指定算例目录)”
//    stWs->addSubWindow(dlg);
//    dlg->show();
//}
void ApplicationCommonWindow::onFileNew()
{
    //qDebug() << "【1】进入 onFileNew";
    //DesignAnalysisDialog* dlg = new DesignAnalysisDialog();
    //qDebug() << "【2】DesignAnalysisDialog 创建完成";

    //QMdiSubWindow* sw = stWs->addSubWindow(dlg);
    //qDebug() << "【3】addSubWindow 完成";

    //sw->show();
    //qDebug() << "【4】sw->show() 完成";

    //// ✅ 现在只调用 onDesign()，不调用其他的
    //qDebug() << "【5】准备调用 onDesign()";
    //dlg->onDesign();
    //qDebug() << "【6】onDesign() 调用完成";
    //myDesignPanel->onDesign();          // 仅生成默认 xml，不弹 MDI

    myDesignPanel->onNewCase();

}

void ApplicationCommonWindow::onFileOpen()
{
    //DesignAnalysisDialog* dlg = new DesignAnalysisDialog();
    //dlg->onLoadXml();              // 触发“加载算例”
    //stWs->addSubWindow(dlg);
    //dlg->show();
    myDesignPanel->onLoadXml();         // 读 xml 并刷新左侧参数
}

void ApplicationCommonWindow::onFileSave()
{
    //DesignAnalysisDialog* dlg = new DesignAnalysisDialog();
    //dlg->onSaveXml();              // 触发“保存算例”
    //stWs->addSubWindow(dlg);
    //dlg->show();
    myDesignPanel->onSaveXml();
}

void ApplicationCommonWindow::onFileSaveAs()
{
    //DesignAnalysisDialog* dlg = new DesignAnalysisDialog();
    //dlg->onSaveXml();              // 触发“保存算例”（自带另存对话框）
    //stWs->addSubWindow(dlg);
    //dlg->show();
    myDesignPanel->onSaveXml();
}



// 生成式方法设计界面 及 界面切换
void ApplicationCommonWindow::onOpenDesignAnalysisDialog()
{
    switchLeftPanel(myDesignPanel);
}

void ApplicationCommonWindow::onOpenGenerativeDesignDialog()
{
    switchLeftPanel(myGenerativePanel);
}

//void ApplicationCommonWindow::switchLeftPanel(QWidget* panel)
//{
//    if (myCurrentLeftPanel == panel) return;
//    myCurrentLeftPanel->hide();
//    panel->show();
//    myCurrentLeftPanel = panel;
//}

void ApplicationCommonWindow::switchLeftPanel(QWidget* panel)
{
    if (myCurrentLeftPanel == panel) return;

    myCurrentLeftPanel->hide();
    panel->show();
    myCurrentLeftPanel = panel;

    QMdiSubWindow* sw = stWs->currentSubWindow();
    if (!sw) return;
    DocumentCommon* doc = qobject_cast<MDIWindow*>(sw->widget())->getDocument();
    if (!doc) return;

    doc->removeAllObjects();

    if (panel == myDesignPanel && !myDesignShape.IsNull())
    {
        doc->getContext()->Display(myDesignShape, AIS_Shaded, 0, false);
    }
    else if (panel == myGenerativePanel && !myGenerativeShape.IsNull())
    {
        doc->getContext()->Display(myGenerativeShape, AIS_Shaded, 0, false);
    }

    doc->fitAll();
}


//void ApplicationCommonWindow::onDesignFinished()
//{
//    QString caseDir = myDesignPanel->caseDir();
//    if (caseDir.isEmpty()) return;
//
//    QString lower = QDir(caseDir).filePath("lower.dat");
//    QString upper = QDir(caseDir).filePath("upper.dat");
//    if (!QFile::exists(lower) || !QFile::exists(upper)) return;
//
//    /* 1. 读点云→TopoDS_Shape */
//    TopoDS_Shape shape = wrShapeFromDat(upper, lower, 40, 100); // 这里是个问题 40 100
//    if (shape.IsNull()) return;
//
//    /* 2. 拿到当前 MDI 文档 */
//    QMdiSubWindow* sw = stWs->currentSubWindow();
//    if (!sw) return;
//    DocumentCommon* doc = qobject_cast<MDIWindow*>(sw->widget())->getDocument();
//    if (!doc) return;
//
//    /* 3. 清空旧模型并显示新模型 */
//    doc->removeAllObjects();                      // 自己写的一个清空函数
//
//    //Handle(AIS_Shape) ais = new AIS_Shape(shape);
//    //doc->getContext()->Display(ais, AIS_Shaded, 0, false);
//
//    myDesignShape = new AIS_Shape(shape);
//    doc->getContext()->Display(myDesignShape, AIS_Shaded, 0, false);
//    doc->fitAll();                                // 视角拉远
//}

void ApplicationCommonWindow::onDesignFinished()
{
    qDebug() << "[DEBUG] onDesignFinished() 被调用";

    QString caseDir = myDesignPanel->caseDir();
    qDebug() << "[DEBUG] caseDir =" << caseDir;
    if (caseDir.isEmpty()) return;

    QString lower = QDir(caseDir).filePath("lower.dat");
    QString upper = QDir(caseDir).filePath("upper.dat");

    /* 0. 确认文件存在 */
    qDebug() << "lower.dat" << lower << QFile::exists(lower);
    qDebug() << "upper.dat" << upper << QFile::exists(upper);

    /* 1. 取界面实时参数 */
    int nStreamLine = myDesignPanel->streamlineCountEdit->text().toInt();
    int nPointsFlow = myDesignPanel->flowEdit->text().toInt();
    int nType = myDesignPanel->typeCombo->currentIndex();
    qDebug() << "Call wrShapeFromDat with" << nStreamLine << nPointsFlow << nType;

    /* 2. 读点云→TopoDS_Shape */
    //TopoDS_Shape shape = wrShapeFromDat(upper, lower, nStreamLine, nPointsFlow);
    TopoDS_Shape shape;
    try {
        shape = wrShapeFromDat(upper, lower, nStreamLine, nPointsFlow, nType);
    }
    catch (Standard_Failure const& e) {
        qDebug() << "[ERROR] wrShapeFromDat 抛出异常："
            << QString::fromLocal8Bit(e.GetMessageString());
        return;
    }

    if (shape.IsNull()) {
        qDebug() << "[DEBUG] wrShapeFromDat 返回了 Null shape";
        return;
    }


    /* 3. 拿到当前 MDI 文档 */
    QMdiSubWindow* sw = stWs->currentSubWindow();
    if (!sw) {
        qDebug() << "[DEBUG] 当前没有 MDI 子窗口";
        return;
    }

    DocumentCommon* doc = qobject_cast<MDIWindow*>(sw->widget())->getDocument();
    if (!doc) return;


    /* 4. 清空旧模型并显示新模型 */
    doc->removeAllObjects();
    myDesignShape = new AIS_Shape(shape);
    doc->getContext()->Display(myDesignShape, AIS_Shaded, 0, false);
    doc->fitAll();
    doc->getContext()->UpdateCurrentViewer();
}

//void ApplicationCommonWindow::onGenerativeDesignFinished(const TopoDS_Shape& shape)
//{
//    QMdiSubWindow* sw = stWs->currentSubWindow();
//    if (!sw) return;
//    DocumentCommon* doc = qobject_cast<MDIWindow*>(sw->widget())->getDocument();
//    if (!doc) return;
//
//    doc->removeAllObjects();
//
//    myGenerativeShape = new AIS_Shape(shape);
//    doc->getContext()->Display(myGenerativeShape, AIS_Shaded, 0, false);
//    doc->fitAll();
//}


// 源文件（ApplicationCommon.cxx）实现
void ApplicationCommonWindow::onGenerativeDesignFinished(const TopoDS_Shape& shape)
{
    if (shape.IsNull()) {
        qDebug() << "[WARN] 生成式设计返回空形状";
        statusBar()->showMessage("生成失败：点云文件异常", 5000);
        return;
    }

    QMdiSubWindow* sw = stWs->currentSubWindow();
    if (!sw) {
        qDebug() << "[WARN] 当前无 MDI 子窗口";
        return;
    }
    DocumentCommon* doc = qobject_cast<MDIWindow*>(sw->widget())->getDocument();
    if (!doc) return;

    doc->removeAllObjects();          // 清空旧模型
    myGenerativeShape = new AIS_Shape(shape);
    doc->getContext()->Display(myGenerativeShape, AIS_Shaded, 0, false);
    doc->fitAll();
}


void ApplicationCommonWindow::onFileExport()
{
    /* 1. 选择保存路径 */
    QString filter = "IGES (*.igs);;STEP (*.step);;PLOT3D (*.xyz);;ICEM (*.prj)";
    QString defName = "waverider";          // 默认文件名
    QString defPath = QDir::current().absoluteFilePath(defName);

    QString filePath = QFileDialog::getSaveFileName(
        this,
        QStringLiteral("导出几何模型"),
        defPath,
        filter,
        nullptr,
        QFileDialog::DontConfirmOverwrite);

    if (filePath.isEmpty()) return;          // 用户取消

    /* 2. 根据后缀决定格式类型（与 DAD 内部一致） */
    int type = 1;   // 1=IGES 2=STEP 3=PLOT3D 4=ICEM
    QString ext = QFileInfo(filePath).suffix().toLower();
    if (ext == "step" || ext == "stp")      type = 2;
    else if (ext == "xyz")                  type = 3;
    else if (ext == "prj")                  type = 4;

    /* 3. 直接调用 DAD 的导出函数 */
    if (!myDesignPanel->caseDir().isEmpty() && myDesignPanel->isDesignDone())
    {
        myDesignPanel->exportGeometry(type, filePath);   // 见下方封装
        statusBar()->showMessage(QStringLiteral("已导出：") + filePath, 3000);
    }
    else
    {
        QMessageBox::information(this,
            QStringLiteral("导出"),
            QStringLiteral("请先完成设计或指定算例目录！"));
    }
}


void ApplicationCommonWindow::onMirrorShape()
{
    QMdiSubWindow* sw = stWs->currentSubWindow();
    if (!sw) return;

    MDIWindow* w = qobject_cast<MDIWindow*>(sw->widget());
    if (!w) return;

    DocumentCommon* doc = w->getDocument();
    if (!doc) return;

    Handle(AIS_InteractiveContext) ctx = doc->getContext();
    if (ctx.IsNull() || ctx->NbSelected() == 0)
    {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("请先选中一个乘波体形状！"));
        return;
    }

    // 获取第一个选中的形状
    ctx->InitSelected();
    const Handle(AIS_InteractiveObject)& ais = ctx->SelectedInteractive();
    if (ais.IsNull()) return;

    Handle(AIS_Shape) aisShape = Handle(AIS_Shape)::DownCast(ais);
    if (aisShape.IsNull()) return;

    TopoDS_Shape original = aisShape->Shape();
    if (original.IsNull()) return;

    // 镜像
    TopoDS_Shape mirrored = mirrorShape(original);
    if (mirrored.IsNull()) return;

    // 清除旧形状
    ctx->Remove(aisShape, false);

    // 显示新形状
    Handle(AIS_Shape) newAis = new AIS_Shape(mirrored);
    ctx->Display(newAis, AIS_Shaded, 0, false);
    doc->fitAll();
}

//void ApplicationCommonWindow::onMirrorShape()
//{
//    QMdiSubWindow* sw = stWs->currentSubWindow();
//    if (!sw) return;
//
//    DocumentCommon* doc = qobject_cast<MDIWindow*>(sw->widget())->getDocument();
//    if (!doc) return;
//
//    Handle(AIS_Shape) aisShape = (myCurrentLeftPanel == myDesignPanel) ? myDesignShape : myGenerativeShape;
//    if (aisShape.IsNull()) return;
//
//    TopoDS_Shape original = aisShape->Shape();
//    if (original.IsNull()) return;
//
//    TopoDS_Shape mirrored = mirrorShape(original);
//    if (mirrored.IsNull()) return;
//
//    // 清除旧形状
//    doc->removeAllObjects();
//
//    // 显示新形状
//    Handle(AIS_Shape) newAis = new AIS_Shape(mirrored);
//    doc->getContext()->Display(newAis, AIS_Shaded, 0, false);
//    doc->fitAll();
//
//    // 更新缓存
//    if (myCurrentLeftPanel == myDesignPanel)
//        myDesignShape = newAis;
//    else
//        myGenerativeShape = newAis;
//}