#ifndef APPLICATIONCOMMON_H
#define APPLICATIONCOMMON_H

#include "DocumentCommon.h"
#include "DesignAnalysisDialog.h"
#include "GenerativeDesignWidget.h"
#include "WRPointCloudReader.h"

#include <Standard_WarningsDisable.hxx>
#include <QMainWindow>
#include <QAction>
#include <QToolBar>
#include <QMenu>
#include <QMdiArea>
#include <QList>
#include <Standard_WarningsRestore.hxx>

#include <AIS_Shape.hxx>
#include <AIS_InteractiveContext.hxx>
#include <AIS_InteractiveObject.hxx>
#include <OpenGl_GraphicDriver.hxx>
#include <OSD_Environment.hxx>

class DesignAnalysisDialog;
class GenerativeDesignWidget;
class WRPointCloudReader;   // 前向

class COMMONSAMPLE_EXPORT ApplicationCommonWindow : public QMainWindow
{
	Q_OBJECT

public:
	enum {
		FileNewId,
		FileOpenId,
		FileSaveId,
		FileExportId,
		FilePrefUseVBOId,
		FileCloseId,
		FilePreferencesId,
		FileQuitId,
		ViewToolId,
		ViewStatusId,
		Design1Id,
		Design2Id,
		HelpAboutId,
	};
	enum {
		DesignId,
		AnalysisId,
		DesignAnalysisId,
		ExportGeomId,
		SaveCaseId,
		LoadCaseId
	};
	enum {
		ToolWireframeId,
		ToolShadingId,
		ToolColorId,
		ToolMaterialId,
		ToolTransparencyId,
		ToolDeleteId
	};

	ApplicationCommonWindow();
	~ApplicationCommonWindow();

	static QMdiArea* getWorkspace();
	static ApplicationCommonWindow* getApplication();
	static QString                  getResourceDir();

	virtual void                     updateFileActions();
	QList<QAction*>* getToolActions();
	QList<QAction*>* getMaterialActions();

	


protected:
	virtual DocumentCommon* createNewDocument();
	int& getNbDocument();

public slots:

	DocumentCommon* onNewDoc();
	void                            onCloseWindow();
	void                            onUseVBO();
	virtual void                    onCloseDocument(DocumentCommon* theDoc);
	virtual void                    onSelectionChanged();
	virtual void                    onAbout();
	void                            onViewToolBar();
	void                            onViewStatusBar();
	void                            onToolAction();
	void                            onCreateNewView();
	void                            onWindowActivated(QWidget* w);
	void                            windowsMenuAboutToShow();
	void                            windowsMenuActivated(bool checked/*int id*/);
	void                            onSetMaterial(int theMaterial);

	// ::添加
	void onOpenDesignAnalysisDialog();
	void onOpenGenerativeDesignDialog(); // 新增
	void switchLeftPanel(QWidget* panel); // 切换面板并保留右侧MDI

	void onGenerativeDesignFinished(const TopoDS_Shape& shape);

	void onFileNew();        // 新建 → DAD::onDesign
	void onFileOpen();       // 打开 → DAD::onLoadXml
	void onFileSave();       // 保存 → DAD::onSaveXml
	void onFileSaveAs();     // 另存 → DAD::onSaveXml
	void onFileExport();   // 导出向导
	void ApplicationCommonWindow::onDesign();

protected:
	virtual void                    resizeEvent(QResizeEvent*);
	bool                            isDocument();
	QMenu* getFilePopup();
	QAction* getFileSeparator();
	QToolBar* getCasCadeBar();

private:
	void                            createStandardOperations();
	void                            createCasCadeOperations();
	void                            createWindowPopup();

private:
	Handle(AIS_Shape) myDesignShape;      // 方法1外形
	Handle(AIS_Shape) myGenerativeShape;  // 方法2外形

private:
	int                             myNbDocuments;
	bool                            myIsDocuments;

	QList<QAction*>                 myStdActions;
	QList<QAction*>                 myToolActions;
	QList<QAction*>                 myMaterialActions;

	DesignAnalysisDialog* myDesignPanel = nullptr;
	GenerativeDesignWidget* myGenerativePanel = nullptr;
	QWidget* myCurrentLeftPanel = nullptr; // 当前显示的面板

	QToolBar* myStdToolBar;
	QToolBar* myCasCadeBar;
	QMenu* myFilePopup;
	QMenu* myWindowPopup;
	QAction* myFileSeparator = nullptr;

	QAction* myDesignAction = nullptr;
	QAction* myAnalysisAction = nullptr;
	QAction* myDesignAnalysisAction = nullptr;
	QAction* myExportGeomAction = nullptr;
	QAction* mySaveCaseAction = nullptr;
	QAction* myLoadCaseAction = nullptr;
	QAction* myGenerateAction = nullptr;

	QAction* myMirrorAction = nullptr;

private slots:
	void onDesignFinished();  // 设计结束→读点云→显示

	void onMirrorShape();

	//void onGenerativeDesignFinished(const TopoDS_Shape& shape);

protected:
	QList<DocumentCommon*>          myDocuments;
};

#endif
