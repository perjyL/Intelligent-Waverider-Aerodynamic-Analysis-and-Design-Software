#if !defined _WIN32
#define QT_CLEAN_NAMESPACE         /* avoid definition of INT32 and INT8 */
#endif

#include "View.h"
#include "ApplicationCommon.h"

#include <Standard_WarningsDisable.hxx>
#include <QApplication>
#include <QPainter>
#include <QMenu>
#include <QColorDialog>
#include <QCursor>
#include <QFileInfo>
#include <QFileDialog>
#include <QMouseEvent>
#include <QRubberBand>
#include <QMdiSubWindow>
#include <QStyleFactory>
#include <QMessageBox>
#if !defined(_WIN32) && (!defined(__APPLE__) || defined(MACOSX_USE_GLX)) && QT_VERSION < 0x050000
  #include <QX11Info>
#endif
#include <Standard_WarningsRestore.hxx>


#include <Graphic3d_GraphicDriver.hxx>
#include <Graphic3d_TextureEnv.hxx>

#include <OcctWindow.h>
#include <Aspect_DisplayConnection.hxx>

#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <gp_Pnt.hxx>

#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Compound.hxx>
#include <BRep_Builder.hxx>

#include <BRepBuilderAPI_MakePolygon.hxx>
#include <TopoDS_Wire.hxx>

#include <Geom_BSplineSurface.hxx>    // 定义 Geom_BSplineSurface
#include <GeomAPI_PointsToBSplineSurface.hxx> // 点阵生成 B-Spline 面
#include <TColgp_Array2OfPnt.hxx>     // 二维点数组
#include <BRepBuilderAPI_MakeFace.hxx> // 构造面
#include <AIS_Shape.hxx>              // 显示
#include <TopoDS_Face.hxx>
#include <Quantity_Color.hxx>
#include <Graphic3d_NameOfMaterial.hxx>


namespace
{
  //! Map Qt buttons bitmask to virtual keys.
  Aspect_VKeyMouse qtMouseButtons2VKeys (Qt::MouseButtons theButtons)
  {
    Aspect_VKeyMouse aButtons = Aspect_VKeyMouse_NONE;
    if ((theButtons & Qt::LeftButton) != 0)
    {
      aButtons |= Aspect_VKeyMouse_LeftButton;
    }
    if ((theButtons & Qt::MiddleButton) != 0)
    {
      aButtons |= Aspect_VKeyMouse_MiddleButton;
    }
    if ((theButtons & Qt::RightButton) != 0)
    {
      aButtons |= Aspect_VKeyMouse_RightButton;
    }
    return aButtons;
  }

  //! Map Qt mouse modifiers bitmask to virtual keys.
  Aspect_VKeyFlags qtMouseModifiers2VKeys (Qt::KeyboardModifiers theModifiers)
  {
    Aspect_VKeyFlags aFlags = Aspect_VKeyFlags_NONE;
    if ((theModifiers & Qt::ShiftModifier) != 0)
    {
      aFlags |= Aspect_VKeyFlags_SHIFT;
    }
    if ((theModifiers & Qt::ControlModifier) != 0)
    {
      aFlags |= Aspect_VKeyFlags_CTRL;
    }
    if ((theModifiers & Qt::AltModifier) != 0)
    {
      aFlags |= Aspect_VKeyFlags_ALT;
    }
    return aFlags;
  }
}

static QCursor* defCursor     = NULL;
static QCursor* handCursor    = NULL;
static QCursor* panCursor     = NULL;
static QCursor* globPanCursor = NULL;
static QCursor* zoomCursor    = NULL;
static QCursor* rotCursor     = NULL;

View::View( Handle(AIS_InteractiveContext) theContext, QWidget* parent )
: QWidget( parent ),
  myIsRaytracing( false ),
  myIsShadowsEnabled (true),
  myIsReflectionsEnabled (false),
  myIsAntialiasingEnabled (false),
  myViewActions( 0 ),
  myRaytraceActions( 0 ),
  myBackMenu( NULL )
{
#if !defined(_WIN32) && (!defined(__APPLE__) || defined(MACOSX_USE_GLX)) && QT_VERSION < 0x050000
  XSynchronize(x11Info().display(),true);
#endif
  myContext = theContext;

  myCurZoom = 0;
  setAttribute(Qt::WA_PaintOnScreen);
  setAttribute(Qt::WA_NoSystemBackground);
  setAttribute(Qt::WA_NativeWindow);

  myDefaultGestures = myMouseGestureMap;
  myCurrentMode = CurAction3d_Nothing;
  setMouseTracking( true );

  initViewActions();
  initCursors();

  setBackgroundRole( QPalette::NoRole );//NoBackground );
  // set focus policy to threat QContextMenuEvent from keyboard  
  setFocusPolicy( Qt::StrongFocus );
  init();
}

View::~View()
{
  delete myBackMenu;
}

void View::init()
{
  if ( myView.IsNull() )
    myView = myContext->CurrentViewer()->CreateView();

  Handle(OcctWindow) hWnd = new OcctWindow ( this );
  myView->SetWindow (hWnd);
  if ( !hWnd->IsMapped() )
  {
    hWnd->Map();
  }
  myView->SetBackgroundColor (Quantity_NOC_BLACK);
  myView->MustBeResized();

  if (myIsRaytracing)
    myView->ChangeRenderingParams().Method = Graphic3d_RM_RAYTRACING;
}

void View::paintEvent( QPaintEvent *  )
{
//  QApplication::syncX();
  myView->InvalidateImmediate();
  FlushViewEvents (myContext, myView, true);
}

void View::resizeEvent( QResizeEvent * )
{
//  QApplication::syncX();
  if( !myView.IsNull() )
  {
    myView->MustBeResized();
  }
}

void View::OnSelectionChanged (const Handle(AIS_InteractiveContext)& ,
                               const Handle(V3d_View)& )
{
  ApplicationCommonWindow::getApplication()->onSelectionChanged();
}

void View::fitAll()
{
  myView->FitAll();
  myView->ZFitAll();
  myView->Redraw();
}

void View::fitArea()
{
  setCurrentAction (CurAction3d_WindowZooming);
}

void View::zoom()
{
  setCurrentAction (CurAction3d_DynamicZooming);
}

void View::pan()
{
  setCurrentAction (CurAction3d_DynamicPanning);
}

void View::rotation()
{
  setCurrentAction (CurAction3d_DynamicRotation);
}

void View::globalPan()
{
  // save the current zoom value
  myCurZoom = myView->Scale();
  // Do a Global Zoom
  myView->FitAll();
  // Set the mode
  setCurrentAction (CurAction3d_GlobalPanning);
}

void View::front()
{
  myView->SetProj( V3d_Yneg );
}

void View::back()
{
  myView->SetProj( V3d_Ypos );
}

void View::top()
{
  myView->SetProj( V3d_Zpos );
}

void View::bottom()
{
  myView->SetProj( V3d_Zneg );
}

void View::left()
{
  myView->SetProj( V3d_Xneg );
}

void View::right()
{
  myView->SetProj( V3d_Xpos );
}

void View::axo()
{
  myView->SetProj( V3d_XposYnegZpos );
}

void View::reset()
{
  myView->Reset();
}

void View::hlrOff()
{
  QApplication::setOverrideCursor( Qt::WaitCursor );
  myView->SetComputedMode (false);
  myView->Redraw();
  QApplication::restoreOverrideCursor();
}

void View::hlrOn()
{
  QApplication::setOverrideCursor( Qt::WaitCursor );
  myView->SetComputedMode (true);
  myView->Redraw();
  QApplication::restoreOverrideCursor();
}

void View::SetRaytracedShadows (bool theState)
{
  myView->ChangeRenderingParams().IsShadowEnabled = theState;

  myIsShadowsEnabled = theState;

  myContext->UpdateCurrentViewer();
}

void View::SetRaytracedReflections (bool theState)
{
  myView->ChangeRenderingParams().IsReflectionEnabled = theState;

  myIsReflectionsEnabled = theState;

  myContext->UpdateCurrentViewer();
}

void View::onRaytraceAction()
{
  QAction* aSentBy = (QAction*)sender();
  
  if (aSentBy == myRaytraceActions->at (ToolRaytracingId))
  {
    bool aState = myRaytraceActions->at (ToolRaytracingId)->isChecked(); 

    QApplication::setOverrideCursor (Qt::WaitCursor);
    if (aState)
      EnableRaytracing();
    else
      DisableRaytracing();
    QApplication::restoreOverrideCursor();
  }

  if (aSentBy == myRaytraceActions->at (ToolShadowsId))
  {
    bool aState = myRaytraceActions->at (ToolShadowsId)->isChecked(); 
    SetRaytracedShadows (aState);
  }

  if (aSentBy == myRaytraceActions->at (ToolReflectionsId))
  {
    bool aState = myRaytraceActions->at (ToolReflectionsId)->isChecked();
    SetRaytracedReflections (aState);
  }

  if (aSentBy == myRaytraceActions->at (ToolAntialiasingId))
  {
    bool aState = myRaytraceActions->at (ToolAntialiasingId)->isChecked();
    SetRaytracedAntialiasing (aState);
  }
}

void View::SetRaytracedAntialiasing (bool theState)
{
  myView->ChangeRenderingParams().IsAntialiasingEnabled = theState;

  myIsAntialiasingEnabled = theState;

  myContext->UpdateCurrentViewer();
}

void View::EnableRaytracing()
{
  if (!myIsRaytracing)
    myView->ChangeRenderingParams().Method = Graphic3d_RM_RAYTRACING;

  myIsRaytracing = true;

  myContext->UpdateCurrentViewer();
}

void View::DisableRaytracing()
{
  if (myIsRaytracing)
    myView->ChangeRenderingParams().Method = Graphic3d_RM_RASTERIZATION;

  myIsRaytracing = false;

  myContext->UpdateCurrentViewer();
}

void View::updateToggled( bool isOn )
{
  QAction* sentBy = (QAction*)sender();

  if( !isOn )
    return;

  for ( int i = ViewFitAllId; i < ViewHlrOffId; i++ )
  {
    QAction* anAction = myViewActions->at( i );
    
    if ( ( anAction == myViewActions->at( ViewFitAreaId ) ) ||
         ( anAction == myViewActions->at( ViewZoomId ) ) ||
         ( anAction == myViewActions->at( ViewPanId ) ) ||
         ( anAction == myViewActions->at( ViewGlobalPanId ) ) ||
         ( anAction == myViewActions->at( ViewRotationId ) ) )
    {
      if ( anAction && ( anAction != sentBy ) )
      {
        anAction->setCheckable( true );
        anAction->setChecked( false );
      }
      else
      {
        if ( sentBy == myViewActions->at( ViewFitAreaId ) )
          setCursor( *handCursor );
        else if ( sentBy == myViewActions->at( ViewZoomId ) )
          setCursor( *zoomCursor );
        else if ( sentBy == myViewActions->at( ViewPanId ) )
          setCursor( *panCursor );
        else if ( sentBy == myViewActions->at( ViewGlobalPanId ) )
          setCursor( *globPanCursor );
        else if ( sentBy == myViewActions->at( ViewRotationId ) )
          setCursor( *rotCursor );
        else
          setCursor( *defCursor );

        sentBy->setCheckable( false );
      }
    }
  }
}

void View::initCursors()
{
  if ( !defCursor )
    defCursor = new QCursor( Qt::ArrowCursor );
  if ( !handCursor )
    handCursor = new QCursor( Qt::PointingHandCursor );
  if ( !panCursor )
    panCursor = new QCursor( Qt::SizeAllCursor );
  if ( !globPanCursor )
    globPanCursor = new QCursor( Qt::CrossCursor );
  if ( !zoomCursor )
    zoomCursor = new QCursor( QPixmap( ApplicationCommonWindow::getResourceDir() + QString( "/" ) + QObject::tr( "ICON_CURSOR_ZOOM" ) ) );
  if ( !rotCursor )
    rotCursor = new QCursor( QPixmap( ApplicationCommonWindow::getResourceDir() + QString( "/" ) + QObject::tr( "ICON_CURSOR_ROTATE" ) ) );
}

QList<QAction*>* View::getViewActions()
{
  initViewActions();
  return myViewActions;
}

QList<QAction*>* View::getRaytraceActions()
{
  initRaytraceActions();
  return myRaytraceActions;
}

/*!
  Get paint engine for the OpenGL viewer. [ virtual public ]
*/
QPaintEngine* View::paintEngine() const
{
  return 0;
}

void View::initViewActions()
{
  if ( myViewActions )
    return;

  myViewActions = new QList<QAction*>();
  QString dir = ApplicationCommonWindow::getResourceDir() + QString( "/" );
  QAction* a;

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_FITALL") ), QObject::tr("MNU_FITALL"), this );
  a->setToolTip( QObject::tr("TBR_FITALL") );
  a->setStatusTip( QObject::tr("TBR_FITALL") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( fitAll() ) );
  myViewActions->insert(ViewFitAllId, a);

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_FITAREA") ), QObject::tr("MNU_FITAREA"), this );
  a->setToolTip( QObject::tr("TBR_FITAREA") );
  a->setStatusTip( QObject::tr("TBR_FITAREA") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( fitArea() ) );

  a->setCheckable( true );
  connect( a, SIGNAL( toggled( bool ) ) , this, SLOT( updateToggled( bool ) ) );
  myViewActions->insert( ViewFitAreaId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_ZOOM") ), QObject::tr("MNU_ZOOM"), this );
  a->setToolTip( QObject::tr("TBR_ZOOM") );
  a->setStatusTip( QObject::tr("TBR_ZOOM") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( zoom() ) );

  a->setCheckable( true );
  connect( a, SIGNAL( toggled(bool) ) , this, SLOT( updateToggled(bool) ) );
  myViewActions->insert( ViewZoomId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_PAN") ), QObject::tr("MNU_PAN"), this );
  a->setToolTip( QObject::tr("TBR_PAN") );
  a->setStatusTip( QObject::tr("TBR_PAN") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( pan() ) );

  a->setCheckable( true );
  connect( a, SIGNAL( toggled(bool) ) , this, SLOT( updateToggled(bool) ) );
  myViewActions->insert( ViewPanId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_GLOBALPAN") ), QObject::tr("MNU_GLOBALPAN"), this );
  a->setToolTip( QObject::tr("TBR_GLOBALPAN") );
  a->setStatusTip( QObject::tr("TBR_GLOBALPAN") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( globalPan() ) );

  a->setCheckable( true );
  connect( a, SIGNAL( toggled(bool) ) , this, SLOT( updateToggled(bool) ) );
  myViewActions->insert( ViewGlobalPanId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_FRONT") ), QObject::tr("MNU_FRONT"), this );
  a->setToolTip( QObject::tr("TBR_FRONT") );
  a->setStatusTip( QObject::tr("TBR_FRONT") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( front() ) );
  myViewActions->insert( ViewFrontId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_BACK") ), QObject::tr("MNU_BACK"), this );
  a->setToolTip( QObject::tr("TBR_BACK") );
  a->setStatusTip( QObject::tr("TBR_BACK") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( back() ) );
  myViewActions->insert(ViewBackId, a);

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_TOP") ), QObject::tr("MNU_TOP"), this );
  a->setToolTip( QObject::tr("TBR_TOP") );
  a->setStatusTip( QObject::tr("TBR_TOP") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( top() ) );
  myViewActions->insert( ViewTopId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_BOTTOM") ), QObject::tr("MNU_BOTTOM"), this );
  a->setToolTip( QObject::tr("TBR_BOTTOM") );
  a->setStatusTip( QObject::tr("TBR_BOTTOM") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( bottom() ) );
  myViewActions->insert( ViewBottomId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_LEFT") ), QObject::tr("MNU_LEFT"), this );
  a->setToolTip( QObject::tr("TBR_LEFT") );
  a->setStatusTip( QObject::tr("TBR_LEFT") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( left() ) );
  myViewActions->insert( ViewLeftId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_RIGHT") ), QObject::tr("MNU_RIGHT"), this );
  a->setToolTip( QObject::tr("TBR_RIGHT") );
  a->setStatusTip( QObject::tr("TBR_RIGHT") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( right() ) );
  myViewActions->insert( ViewRightId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_AXO") ), QObject::tr("MNU_AXO"), this );
  a->setToolTip( QObject::tr("TBR_AXO") );
  a->setStatusTip( QObject::tr("TBR_AXO") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( axo() ) );
  myViewActions->insert( ViewAxoId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_ROTATION") ), QObject::tr("MNU_ROTATION"), this );
  a->setToolTip( QObject::tr("TBR_ROTATION") );
  a->setStatusTip( QObject::tr("TBR_ROTATION") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( rotation() ) );
  a->setCheckable( true );
  connect( a, SIGNAL( toggled(bool) ) , this, SLOT( updateToggled(bool) ) );
  myViewActions->insert( ViewRotationId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_RESET") ), QObject::tr("MNU_RESET"), this );
  a->setToolTip( QObject::tr("TBR_RESET") );
  a->setStatusTip( QObject::tr("TBR_RESET") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( reset() ) );
  myViewActions->insert( ViewResetId, a );

  QActionGroup* ag = new QActionGroup( this );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_HLROFF") ), QObject::tr("MNU_HLROFF"), this );
  a->setToolTip( QObject::tr("TBR_HLROFF") );
  a->setStatusTip( QObject::tr("TBR_HLROFF") );
  connect( a, SIGNAL( triggered() ) , this, SLOT( hlrOff() ) );
  a->setCheckable( true );
  ag->addAction(a);
  myViewActions->insert(ViewHlrOffId, a);

  a = new QAction( QPixmap( dir+QObject::tr("ICON_VIEW_HLRON") ), QObject::tr("MNU_HLRON"), this );
  a->setToolTip( QObject::tr("TBR_HLRON") );
  a->setStatusTip( QObject::tr("TBR_HLRON") );
  connect( a, SIGNAL( triggered() ) ,this, SLOT( hlrOn() ) );
  
  a->setCheckable( true );
  ag->addAction(a);
  myViewActions->insert( ViewHlrOnId, a );
}

void View::initRaytraceActions()
{
  if ( myRaytraceActions )
    return;

  myRaytraceActions = new QList<QAction*>();
  QString dir = ApplicationCommonWindow::getResourceDir() + QString( "/" );
  QAction* a;

  a = new QAction( QPixmap( dir+QObject::tr("ICON_TOOL_RAYTRACING") ), QObject::tr("MNU_TOOL_RAYTRACING"), this );
  a->setToolTip( QObject::tr("TBR_TOOL_RAYTRACING") );
  a->setStatusTip( QObject::tr("TBR_TOOL_RAYTRACING") );
  a->setCheckable( true );
  a->setChecked( false );
  connect( a, SIGNAL( triggered() ) , this, SLOT( onRaytraceAction() ) );
  myRaytraceActions->insert( ToolRaytracingId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_TOOL_SHADOWS") ), QObject::tr("MNU_TOOL_SHADOWS"), this );
  a->setToolTip( QObject::tr("TBR_TOOL_SHADOWS") );
  a->setStatusTip( QObject::tr("TBR_TOOL_SHADOWS") );
  a->setCheckable( true );
  a->setChecked( true );
  connect( a, SIGNAL( triggered() ) , this, SLOT( onRaytraceAction() ) );
  myRaytraceActions->insert( ToolShadowsId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_TOOL_REFLECTIONS") ), QObject::tr("MNU_TOOL_REFLECTIONS"), this );
  a->setToolTip( QObject::tr("TBR_TOOL_REFLECTIONS") );
  a->setStatusTip( QObject::tr("TBR_TOOL_REFLECTIONS") );
  a->setCheckable( true );
  a->setChecked( false );
  connect( a, SIGNAL( triggered() ) , this, SLOT( onRaytraceAction() ) );
  myRaytraceActions->insert( ToolReflectionsId, a );

  a = new QAction( QPixmap( dir+QObject::tr("ICON_TOOL_ANTIALIASING") ), QObject::tr("MNU_TOOL_ANTIALIASING"), this );
  a->setToolTip( QObject::tr("TBR_TOOL_ANTIALIASING") );
  a->setStatusTip( QObject::tr("TBR_TOOL_ANTIALIASING") );
  a->setCheckable( true );
  a->setChecked( false );
  connect( a, SIGNAL( triggered() ) , this, SLOT( onRaytraceAction() ) );
  myRaytraceActions->insert( ToolAntialiasingId, a );
}

void View::activateCursor( const CurrentAction3d mode )
{
  switch( mode )
  {
    case CurAction3d_DynamicPanning:
      setCursor( *panCursor );
      break;
    case CurAction3d_DynamicZooming:
      setCursor( *zoomCursor );
      break;
    case CurAction3d_DynamicRotation:
      setCursor( *rotCursor );
      break;
    case CurAction3d_GlobalPanning:
      setCursor( *globPanCursor );
      break;
    case CurAction3d_WindowZooming:
      setCursor( *handCursor );
      break;
    case CurAction3d_Nothing:
    default:
      setCursor( *defCursor );
      break;
  }
}

void View::mousePressEvent (QMouseEvent* theEvent)
{
  const Graphic3d_Vec2i aPnt (theEvent->pos().x(), theEvent->pos().y());
  const Aspect_VKeyFlags aFlags = qtMouseModifiers2VKeys (theEvent->modifiers());
  if (!myView.IsNull()
    && UpdateMouseButtons (aPnt,
                           qtMouseButtons2VKeys (theEvent->buttons()),
                           aFlags,
                           false))
  {
    updateView();
  }
  myClickPos = aPnt;
}

void View::mouseReleaseEvent (QMouseEvent* theEvent)
{
  const Graphic3d_Vec2i aPnt (theEvent->pos().x(), theEvent->pos().y());
  const Aspect_VKeyFlags aFlags = qtMouseModifiers2VKeys (theEvent->modifiers());
  if (!myView.IsNull()
    && UpdateMouseButtons (aPnt,
                           qtMouseButtons2VKeys (theEvent->buttons()),
                           aFlags,
                           false))
  {
    updateView();
  }

  if (myCurrentMode == CurAction3d_GlobalPanning)
  {
    myView->Place (aPnt.x(), aPnt.y(), myCurZoom);
  }
  if (myCurrentMode != CurAction3d_Nothing)
  {
    setCurrentAction (CurAction3d_Nothing);
  }
  if (theEvent->button() == Qt::RightButton
   && (aFlags & Aspect_VKeyFlags_CTRL) == 0
   && (myClickPos - aPnt).cwiseAbs().maxComp() <= 4)
  {
    Popup (aPnt.x(), aPnt.y());
  }
}

void View::mouseMoveEvent (QMouseEvent* theEvent)
{
  const Graphic3d_Vec2i aNewPos (theEvent->pos().x(), theEvent->pos().y());
  if (!myView.IsNull()
    && UpdateMousePosition (aNewPos,
                            qtMouseButtons2VKeys (theEvent->buttons()),
                            qtMouseModifiers2VKeys (theEvent->modifiers()),
                            false))
  {
    updateView();
  }
}

//==============================================================================
//function : wheelEvent
//purpose  :
//==============================================================================
void View::wheelEvent (QWheelEvent* theEvent)
{
  const Graphic3d_Vec2i aPos (theEvent->pos().x(), theEvent->pos().y());
  if (!myView.IsNull()
    && UpdateZoom (Aspect_ScrollDelta (aPos, theEvent->delta() / 8)))
  {
    updateView();
  }
}

// =======================================================================
// function : updateView
// purpose  :
// =======================================================================
void View::updateView()
{
  update();
}

void View::defineMouseGestures()
{
  myMouseGestureMap.Clear();
  AIS_MouseGesture aRot = AIS_MouseGesture_RotateOrbit;
  activateCursor (myCurrentMode);
  switch (myCurrentMode)
  {
    case CurAction3d_Nothing:
    {
      noActiveActions();
      myMouseGestureMap = myDefaultGestures;
      break;
    }
    case CurAction3d_DynamicZooming:
    {
      myMouseGestureMap.Bind (Aspect_VKeyMouse_LeftButton, AIS_MouseGesture_Zoom);
      break;
    }
    case CurAction3d_GlobalPanning:
    {
      break;
    }
    case CurAction3d_WindowZooming:
    {
      myMouseGestureMap.Bind (Aspect_VKeyMouse_LeftButton, AIS_MouseGesture_ZoomWindow);
      break;
    }
    case CurAction3d_DynamicPanning:
    {
      myMouseGestureMap.Bind (Aspect_VKeyMouse_LeftButton, AIS_MouseGesture_Pan);
      break;
    }
    case CurAction3d_DynamicRotation:
    {
      myMouseGestureMap.Bind (Aspect_VKeyMouse_LeftButton, aRot);
      break;
    }
  }
}

void View::Popup( const int /*x*/, const int /*y*/ )
{
  ApplicationCommonWindow* stApp = ApplicationCommonWindow::getApplication();
  QMdiArea* ws = ApplicationCommonWindow::getWorkspace();
  QMdiSubWindow* w = ws->activeSubWindow();
  if ( myContext->NbSelected() )
  {
    QList<QAction*>* aList = stApp->getToolActions();
    QMenu* myToolMenu = new QMenu( 0 );
    myToolMenu->addAction( aList->at( ApplicationCommonWindow::ToolWireframeId ) );
    myToolMenu->addAction( aList->at( ApplicationCommonWindow::ToolShadingId ) );
    myToolMenu->addAction( aList->at( ApplicationCommonWindow::ToolColorId ) );
        
    QMenu* myMaterMenu = new QMenu( myToolMenu );

    QList<QAction*>* aMeterActions = ApplicationCommonWindow::getApplication()->getMaterialActions();
        
    QString dir = ApplicationCommonWindow::getResourceDir() + QString( "/" );
    myMaterMenu = myToolMenu->addMenu( QPixmap( dir+QObject::tr("ICON_TOOL_MATER")), QObject::tr("MNU_MATER") );
    for ( int i = 0; i < aMeterActions->size(); i++ )
      myMaterMenu->addAction( aMeterActions->at( i ) );
       
    myToolMenu->addAction( aList->at( ApplicationCommonWindow::ToolTransparencyId ) );
    myToolMenu->addAction( aList->at( ApplicationCommonWindow::ToolDeleteId ) );
    addItemInPopup(myToolMenu);
    myToolMenu->exec( QCursor::pos() );
    delete myToolMenu;
  }
  else
  {
    if (!myBackMenu)
    {
      myBackMenu = new QMenu( 0 );

      QAction* a = new QAction( QObject::tr("MNU_CH_BACK"), this );
      a->setToolTip( QObject::tr("TBR_CH_BACK") );
      connect( a, SIGNAL( triggered() ), this, SLOT( onBackground() ) );
      myBackMenu->addAction( a );  
      addItemInPopup(myBackMenu);

      a = new QAction( QObject::tr("MNU_CH_ENV_MAP"), this );
      a->setToolTip( QObject::tr("TBR_CH_ENV_MAP") );
      connect( a, SIGNAL( triggered() ), this, SLOT( onEnvironmentMap() ) );
      a->setCheckable( true );
      a->setChecked( false );
      myBackMenu->addAction( a );  
      addItemInPopup(myBackMenu);

      // ::添加右键加载乘波体表面文件
      QAction* loadlineAction = new QAction(tr("Load Line"), this);
      connect(loadlineAction, &QAction::triggered, this, [this]() {
          QString fileName = QFileDialog::getOpenFileName(this, tr("Open Upper Surface File"), "", tr("DAT Files (*.dat)"));
          if (fileName.isEmpty()) return;

          std::vector<gp_Pnt> points;
          try {
              int I = 0, J = 0;
              if (!readDatFile(fileName.toStdString(), points, I, J)) {
                  QMessageBox::warning(this, tr("Error"), tr("Failed to read file."));
                  return;
              }
              if (points.empty()) {
                  QMessageBox::warning(this, tr("Error"), tr("No points in file."));
                  return;
              }

              // 构建 OCCT 对象（线对象）
              BRepBuilderAPI_MakePolygon mkPoly;
              for (const auto& p : points) {
                  mkPoly.Add(p);
              }
              TopoDS_Wire wire = mkPoly.Wire();
              Handle(AIS_Shape) aisWire = new AIS_Shape(wire);
              myContext->Display(aisWire, Standard_True);

              myUpperPoints = points;  // 保存数据
              myView->Redraw();
          }
          catch (std::exception& e) {
              QMessageBox::critical(this, tr("Exception"), e.what());
          }
          catch (...) {
              QMessageBox::critical(this, tr("Exception"), tr("Unknown exception occurred."));
          }
          });
      myBackMenu->addAction(loadlineAction);

      // ::添加右键加载乘波体表面文件
      QAction* loadsurfaceAction = new QAction(tr("Load Surface"), this);
      connect(loadsurfaceAction, &QAction::triggered, this, [=]() {
          loadSurfaceFromDat(this, myContext, myView);
          });
      myBackMenu->addAction(loadsurfaceAction);

      //QAction* loadsurfaceAction = new QAction(tr("Load Surface"), this);
      //connect(loadsurfaceAction, &QAction::triggered, this, [this]() {
      //    QString fileName = QFileDialog::getOpenFileName(this, tr("Open Upper Surface File"), "", tr("DAT Files (*.dat)"));
      //    if (fileName.isEmpty()) return;

      //    std::vector<gp_Pnt> points;
      //    try {
      //        int I = 0, J = 0;
      //        if (!readDatFile(fileName.toStdString(), points, I, J)) {
      //            QMessageBox::warning(this, tr("Error"), tr("Failed to read file."));
      //            return;
      //        }
      //        if (points.empty()) {
      //            QMessageBox::warning(this, tr("Error"), tr("No points in file."));
      //            return;
      //        }

      //        // 构建 OCCT 对象（面对象）
      //        // 假设 myUpperPoints 已经保存，I, J 已知
      //        try {
      //            if (myUpperPoints.empty() || I <= 1 || J <= 1) {
      //                QMessageBox::warning(this, tr("Error"), tr("Invalid point grid."));
      //                return;
      //            }

      //            TColgp_Array2OfPnt points2D(1, I, 1, J); // I列，J行
      //            //for (int j = 0; j < J; j++) {          // 流线编号
      //            //    for (int i = 0; i < I; i++) {      // 流线上的点
      //            //        points2D.SetValue(i + 1, j + 1, myUpperPoints[j * I + i]);
      //            //    }
      //            //}

      //            for (int j = 0; j < J; j++) {
      //                for (int i = 0; i < I; i++) {
      //                    points2D.SetValue(i + 1, j + 1, points[j * I + (I - 1 - i)]);
      //                }
      //            }


      //            // 使用 GeomAPI_PointsToBSplineSurface 生成光滑面
      //            GeomAPI_PointsToBSplineSurface surfMaker(points2D);
      //            Handle(Geom_BSplineSurface) bsplineSurf = surfMaker.Surface();

      //            // 转换成 TopoDS_Face
      //            TopoDS_Face face = BRepBuilderAPI_MakeFace(bsplineSurf, 1e-6);
      //            Handle(AIS_Shape) aisSurf = new AIS_Shape(face);
      //            myContext->Display(aisSurf, Standard_True);
      //            myView->Redraw();
      //        }
      //        catch (Standard_Failure& e) {
      //            QMessageBox::critical(this, tr("OCCT Exception"), e.GetMessageString());
      //        }
      //        catch (std::exception& e) {
      //            QMessageBox::critical(this, tr("STD Exception"), e.what());
      //        }
      //        catch (...) {
      //            QMessageBox::critical(this, tr("Exception"), tr("Unknown exception occurred."));
      //        }

      //    }
      //    catch (std::exception& e) {
      //        QMessageBox::critical(this, tr("Exception"), e.what());
      //    }
      //    catch (...) {
      //        QMessageBox::critical(this, tr("Exception"), tr("Unknown exception occurred."));
      //    }
      //    });
      //myBackMenu->addAction(loadsurfaceAction);

      /*QAction* loadBottomAction = new QAction(tr("Load Lower Surface"), this);
      connect(loadBottomAction, &QAction::triggered, this, [this]() {
          QString fileName = QFileDialog::getOpenFileName(this, tr("Open Lower Surface File"), "", tr("DAT Files (*.dat)"));
          if (!fileName.isEmpty()) {
              std::vector<gp_Pnt> points;
              if (readDatFile(fileName.toStdString(), points)) {
                  myLowerPoints = points;
                  myView->Redraw();
              }
          }
          });
      myBackMenu->addAction(loadBottomAction);*/
    }

    myBackMenu->exec( QCursor::pos() );
  }
  if ( w )
    w->setFocus();
}

void View::addItemInPopup( QMenu* /*theMenu*/)
{
}

void View::noActiveActions()
{
    for ( int i = ViewFitAllId; i < ViewHlrOffId ; i++ )
    {
        QAction* anAction = myViewActions->at( i );
        if( ( anAction == myViewActions->at( ViewFitAreaId ) ) ||
            ( anAction == myViewActions->at( ViewZoomId ) ) ||
            ( anAction == myViewActions->at( ViewPanId ) ) ||
            ( anAction == myViewActions->at( ViewGlobalPanId ) ) ||
            ( anAction == myViewActions->at( ViewRotationId ) ) )
        {
            setCursor( *defCursor );
            anAction->setCheckable( true );
            anAction->setChecked( false );
        }
    }
}

void View::onBackground()
{
    QColor aColor ;
    Standard_Real R1;
    Standard_Real G1;
    Standard_Real B1;
    myView->BackgroundColor(Quantity_TOC_RGB,R1,G1,B1);
    aColor.setRgb((Standard_Integer)(R1 * 255), (Standard_Integer)(G1 * 255), (Standard_Integer)(B1 * 255));

    QColor aRetColor = QColorDialog::getColor(aColor);

    if( aRetColor.isValid() )
    {
        R1 = aRetColor.red()/255.;
        G1 = aRetColor.green()/255.;
        B1 = aRetColor.blue()/255.;
        myView->SetBackgroundColor(Quantity_TOC_RGB,R1,G1,B1);
    }
    myView->Redraw();
}

void View::onEnvironmentMap()
{
  if (myBackMenu->actions().at(1)->isChecked())
  {
    QString fileName = QFileDialog::getOpenFileName(this, tr("Open File"), "",
                           tr("All Image Files (*.bmp *.gif *.jpg *.jpeg *.png *.tga)"));
    
    const TCollection_AsciiString anUtf8Path (fileName.toUtf8().data());
    
    Handle(Graphic3d_TextureEnv) aTexture = new Graphic3d_TextureEnv( anUtf8Path );

    myView->SetTextureEnv (aTexture);
  }
  else
  {
    myView->SetTextureEnv (Handle(Graphic3d_TextureEnv)());
  }
  
  myView->Redraw();
}

bool View::dump(Standard_CString theFile)
{
  return myView->Dump(theFile);
}

Handle(V3d_View)& View::getView()
{
  return myView;
}

Handle(AIS_InteractiveContext)& View::getContext()
{
  return myContext;
}

View::CurrentAction3d View::getCurrentMode()
{
  return myCurrentMode;
}

// ::修改
bool View::readDatFile(const std::string& fileName, std::vector<gp_Pnt>& points, int& I, int& J)
{
    points.clear();
    I = 0;
    J = 0;

    std::ifstream infile(fileName);
    if (!infile.is_open()) return false;

    std::string line;
    int lineCount = 0;

    while (std::getline(infile, line))
    {
        ++lineCount;

        // 第二行 ZONE I=... J=...
        if (lineCount == 2)
        {
            // 提取 I 和 J
            std::string::size_type posI = line.find("I=");
            std::string::size_type posJ = line.find("J=");
            if (posI != std::string::npos && posJ != std::string::npos)
            {
                std::stringstream ssI(line.substr(posI + 2, posJ - posI - 2));
                ssI >> I;
                std::stringstream ssJ(line.substr(posJ + 2));
                ssJ >> J;
            }
        }
        else if (lineCount > 2)
        {
            // 数据行，按空格分割
            std::stringstream ss(line);
            double x, y, z;
            ss >> x >> y >> z;
            points.push_back(gp_Pnt(x, y, z));
        }
    }

    // 检查点数是否匹配
    if (points.size() != size_t(I * J)) return false;

    return true;
}

//bool View::readDatFile(const std::string& filename, std::vector<gp_Pnt>& points, int& I, int& J)
//{
//    std::ifstream infile(filename);
//    if (!infile.is_open()) return false;
//
//    std::string line;
//    int lineCount = 0;
//
//    while (std::getline(infile, line)) {
//        lineCount++;
//        // 读取 ZONE 行获取 I 和 J
//        if (line.find("ZONE") != std::string::npos) {
//            size_t posI = line.find("I=");
//            size_t posJ = line.find("J=");
//            if (posI == std::string::npos || posJ == std::string::npos) return false;
//
//            I = std::stoi(line.substr(posI + 2, line.find(' ', posI) - posI - 2));
//            J = std::stoi(line.substr(posJ + 2, line.find(' ', posJ) - posJ - 2));
//        }
//        else if (lineCount > 2) { // 数据行从第三行开始
//            std::istringstream iss(line);
//            double x, y, z;
//            double dummy;
//            // X,Y,Z,U,V,W,RHO,P,T -> 我们只取 X,Y,Z
//            if (!(iss >> x >> y >> z >> dummy >> dummy >> dummy >> dummy >> dummy >> dummy)) continue;
//            points.emplace_back(x, y, z);
//        }
//    }
//
//    // 校验点数量
//    if ((int)points.size() != I * J) return false;
//    return true;
//}

// 加载 DAT 文件并生成 BSpline 面
void View::loadSurfaceFromDat(View* view, Handle(AIS_InteractiveContext) context, Handle(V3d_View) aView)
{
    QString fileName = QFileDialog::getOpenFileName(view, QObject::tr("Open Surface File"), "", QObject::tr("DAT Files (*.dat)"));
    if (fileName.isEmpty()) return;

    std::vector<gp_Pnt> points;
    int I = 0, J = 0;
    if (!readDatFile(fileName.toStdString(), points, I, J)) {
        QMessageBox::warning(view, QObject::tr("Error"), QObject::tr("Failed to read file."));
        return;
    }
    if (points.empty() || I <= 1 || J <= 1 || points.size() != I * J) {
        QMessageBox::warning(view, QObject::tr("Error"), QObject::tr("Invalid or empty surface points."));
        return;
    }

    try {
        // 填充二维点数组
        TColgp_Array2OfPnt arr(1, I, 1, J);
        for (int i = 0; i < I; ++i) {
            for (int j = 0; j < J; ++j) {
                arr.SetValue(i + 1, j + 1, points[i * J + j]);  // 注意 +1
            }
        }

        // 构建 B-Spline 面
        Handle(Geom_BSplineSurface) surface = GeomAPI_PointsToBSplineSurface(arr).Surface();
        TopoDS_Face face = BRepBuilderAPI_MakeFace(surface, 1e-6);
        Handle(AIS_Shape) aisFace = new AIS_Shape(face);

        context->Display(aisFace, Standard_True);
        aView->Redraw();
    }
    catch (Standard_Failure& e) {
        QMessageBox::critical(view, QObject::tr("OCCT Error"), e.GetMessageString());
    }
    catch (std::exception& e) {
        QMessageBox::critical(view, QObject::tr("Exception"), e.what());
    }
    catch (...) {
        QMessageBox::critical(view, QObject::tr("Exception"), QObject::tr("Unknown error"));
    }
}


void View::loadUpperSurface(const QString& fileName)
{
    myUpperPoints.clear();
    int I = 0, J = 0;
    if (!readDatFile(fileName.toStdString(), myUpperPoints, I, J))
        return;

    // 构建二维点数组
    TColgp_Array2OfPnt array(1, I, 1, J);
    for (int j = 0; j < J; ++j)
        for (int i = 0; i < I; ++i)
            array.SetValue(i + 1, j + 1, myUpperPoints[i + j * I]);

    // 生成光滑 B-Spline 曲面
    GeomAPI_PointsToBSplineSurface surfBuilder(array);
    Handle(Geom_BSplineSurface) bsplineSurf = surfBuilder.Surface();

    // 使用 BRepBuilderAPI_MakeFace 直接生成面
    TopoDS_Face face = BRepBuilderAPI_MakeFace(bsplineSurf, 1.0e-6);

    // 显示曲面
    if (myUpperShape) myContext->Remove(myUpperShape, Standard_False);
    myUpperShape = new AIS_Shape(face);
    myUpperShape->SetMaterial(Graphic3d_NOM_PLASTIC);
    myUpperShape->SetColor(Quantity_NOC_BLUE1);
    myContext->Display(myUpperShape, Standard_True);
}



//void View::loadUpperSurface(const QString& fileName)
//{
//    myUpperPoints.clear();
//    if (!readDatFile(fileName.toStdString(), myUpperPoints))
//        return;
//
//    // 使用线段连接点，简单折线显示
//    BRep_Builder builder;
//    TopoDS_Compound compound;
//    builder.MakeCompound(compound);
//
//    for (size_t i = 1; i < myUpperPoints.size(); ++i)
//    {
//        TopoDS_Edge edge = BRepBuilderAPI_MakeEdge(myUpperPoints[i - 1], myUpperPoints[i]);
//        builder.Add(compound, edge);
//    }
//
//    myUpperShape = new AIS_Shape(compound);
//    myContext->Display(myUpperShape, Standard_True);
//    
//}

//void View::loadLowerSurface(const QString& fileName)
//{
//    myLowerPoints.clear();
//    if (!readDatFile(fileName.toStdString(), myLowerPoints))
//        return;
//
//    BRep_Builder builder;
//    TopoDS_Compound compound;
//    builder.MakeCompound(compound);
//
//    for (size_t i = 1; i < myLowerPoints.size(); ++i)
//    {
//        TopoDS_Edge edge = BRepBuilderAPI_MakeEdge(myLowerPoints[i - 1], myLowerPoints[i]);
//        builder.Add(compound, edge);
//    }
//
//    myLowerShape = new AIS_Shape(compound);
//    myContext->Display(myLowerShape, Standard_True);
//
//}

