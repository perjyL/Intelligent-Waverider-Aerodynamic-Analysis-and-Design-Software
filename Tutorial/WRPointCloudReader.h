#ifndef WRPOINTCLOUDREADER_H
#define WRPOINTCLOUDREADER_H

/*
 *  乘波体点云 → IGES/STEP 转换器
 *  读入 Tecplot 格式上下表面点云，生成 OCCT TopoDS_Shape，
 *  并可导出 IGES/STEP 文件，供主界面直接调用。
 */

 /***************  OCCT  ***************/
#include <Standard_WarningsDisable.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Edge.hxx>  
#include <TopoDS_Wire.hxx>   
#include <TColgp_Array2OfPnt.hxx>
#include <TColgp_HArray1OfPnt.hxx>
#include <Standard_Boolean.hxx>
#include <Standard_CString.hxx>
#include <Standard_WarningsRestore.hxx>

/***************  Qt  ***************/
#include <QString>

/**
 * @brief 从 Tecplot ASCII 文件读取点云，返回 OCCT 二维数组
 * @param nStreamLine          流线数量 J
 * @param nPointsOnStreamLine  每条流线点数 I
 * @param dataFilePath         文件路径（UTF-8）
 * @return TColgp_Array2OfPnt(1..J,1..I)  按“先流线、后点序号”存储
 */
TColgp_Array2OfPnt readWRTecData(int nStreamLine,
    int nPointsOnStreamLine,
    const std::string& dataFilePath);

/**
 * @brief 把一条流线上的点插值成 B 样条边
 */
TopoDS_Edge makeEdgeByInterpolate(const Handle(TColgp_HArray1OfPnt)& pntsOnAStreamLine);

/**
 * @brief 由上下表面一条流线+首尾直线围成封闭截面线
 */
TopoDS_Wire makeWireOfWRSection(int nPntsOnStreamLine,
    const Handle(TColgp_HArray1OfPnt)& pointsOnUpperSL,
    const Handle(TColgp_HArray1OfPnt)& pointsOnLowerSL);

/**
 * @brief 所有截面扫掠成最终 TopoDS_Shape（壳或体）
 */
TopoDS_Shape generateWRBRepShape(int nStreamLine,
    int nPointsOnStreamLine,
    const TColgp_Array2OfPnt& pointsOnUpper,
    const TColgp_Array2OfPnt& pointsOnLower);

/**
 * @brief 将 TopoDS_Shape 写出为 IGES 文件
 * @return Standard_True 成功
 */
Standard_Boolean exchangeWRBRepToIGES(const TopoDS_Shape& waveRiderShape,
    Standard_CString igesFilePath);

/**
 * @brief 将 TopoDS_Shape 写出为 STEP 文件
 */
void exchangeWRBRepToSTEP(const TopoDS_Shape& waveRiderShape,
    Standard_CString stepFilePath);

/**
 * @brief GUI 直接调用的“一站式”接口
 *        给定上下表面 Tecplot 路径 + 尺寸，返回 TopoDS_Shape
 */
TopoDS_Shape wrShapeFromDat(const QString& lowerDat,
    const QString& upperDat,
    int nStreamLine,
    int nPointsOnStreamLine,
    int typeComboIndex);

#endif // WRPOINTCLOUDREADER_H