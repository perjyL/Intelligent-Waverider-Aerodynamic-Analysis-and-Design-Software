// === OCCT / 常用头文件 ===
// BRep (Boundary Representation) 工具与建模算法
#include <BRep_Tool.hxx>
#include <BRepAlgoAPI_Fuse.hxx>

// BRep 构造 API：顶点/边/面/线圈/变换
#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_Transform.hxx>

// 倒角/圆角
#include <BRepFilletAPI_MakeFillet.hxx>

// 常用 BRep 库函数
#include <BRepLib.hxx>

// 偏移 / ThickSolid / 通过截面生成实体
#include <BRepOffsetAPI_MakeThickSolid.hxx>
#include <BRepOffsetAPI_ThruSections.hxx>

// 基元生成：圆柱 / 棱柱
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>

// 曲线构造（几何构造器）
#include <GC_MakeArcOfCircle.hxx>
#include <GC_MakeSegment.hxx>

// 2D 曲线构造
#include <GCE2d_MakeSegment.hxx>

// 几何基元：点/向量/坐标系/变换 等
#include <gp.hxx>
#include <gp_Ax1.hxx>
#include <gp_Ax2.hxx>
#include <gp_Ax2d.hxx>
#include <gp_Dir.hxx>
#include <gp_Dir2d.hxx>
#include <gp_Pnt.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec.hxx>

// 曲面/线/插值/样条等
#include <Geom_CylindricalSurface.hxx>
#include <Geom_Plane.hxx>
#include <Geom_Surface.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <Geom_Line.hxx>

#include <GeomAPI_Interpolate.hxx>
#include <GeomAPI_PointsToBSplineSurface.hxx>

#include <Geom2d_Ellipse.hxx>
#include <Geom2d_TrimmedCurve.hxx>

// 拓扑遍历
#include <TopExp_Explorer.hxx>

// TopoDS 基本形状类型
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Compound.hxx>

// IGES / STEP 导出控制器
#include <IGESControl_Controller.hxx> 
#include <IGESControl_Writer.hxx> 
#include <STEPControl_Controller.hxx> 
#include <STEPControl_Writer.hxx> 

// 用于处理点云与 C++ I/O
#include <vector>
#include <TColgp_Array2OfPnt.hxx>
#include <iostream>
#include <fstream>
#include <Qstring> // 注意：Qt 的 QString



// === 函数声明（接口） ===
// 从 Tecplot 风格的 dat 文件读取点云（按行流线组织），返回二维数组：
// 第一个维度 1..nStreamLine（流线索引），第二个维度 1..nPointsOnStreamLine（流线内点序号）
//TColgp_Array2OfPnt readWRTecData(int nStreamLine, int nPointsOnStreamLine, std::string dataFilePath);

// 统一 readWRTecData 的声明为使用 const std::string&（避免拷贝，避免重载歧义）
TColgp_Array2OfPnt readWRTecData(int nStreamLine, int nPointsOnStreamLine, const std::string& dataFilePath);


// 将一条流线的点（Handle(TColgp_HArray1OfPnt)）插值为一条光滑的 Edge（样条曲线）
TopoDS_Edge makeEdgeByInterpolate(Handle(TColgp_HArray1OfPnt) pntsOnAStreamLine);

// 给定上表面与下表面的一条截面点集，生成该截面的 Wire（下表面边、基底边、上表面边）
TopoDS_Wire makeWireOfWRSection(int nPntsOnStreamLine, Handle(TColgp_HArray1OfPnt) pointsOnUpperSL, Handle(TColgp_HArray1OfPnt) pointsOnLowerSL);

// 使用 ThruSections 将多截面 Wire 连成实体（Shape）
TopoDS_Shape generateWRBRepShape(int nStreamLine, int nPointsOnStreamLine, TColgp_Array2OfPnt pointsOnUpper, TColgp_Array2OfPnt pointsOnLower);

// 导出到 IGES（返回是否成功）
Standard_Boolean exchangeWRBRepToIGES(TopoDS_Shape waveRiderShape, Standard_CString igesFilePath);

// 导出到 STEP（无返回值）
void exchangeWRBRepToSTEP(TopoDS_Shape waveRiderShape, Standard_CString stepFilePath);

// 用于 UI 层：从两个 dat 文件生成 TopoDS_Shape（upper & lower）
TopoDS_Shape wrShapeFromDat(const QString& lowerDat, const QString& upperDat, int nStreamLine, int nPointsOnStreamLine);




// 完整实现：包含原有函数 + 分区（double-sweep）生成和安全容错
// 说明：请将此文件直接替换你工程中的对应实现，并在 UI 回调中根据 typeCombo->currentIndex() 传入 splitForDoubleSweep=true

// ------------------------------------------------------------------
// 辅助函数
// ------------------------------------------------------------------
static bool IsDegenerateStreamline(const TColgp_Array1OfPnt& arr)
{
    if (arr.Length() <= 1) return true;
    const double tol = 1e-9;
    const gp_Pnt& p0 = arr(1);
    for (Standard_Integer i = 2; i <= arr.Length(); ++i) {
        if (p0.Distance(arr(i)) > tol) return false;
    }
    return true;
}

static gp_Pnt SnapMid(const gp_Pnt& a, const gp_Pnt& b)
{
    return gp_Pnt((a.X() + b.X()) * 0.5, (a.Y() + b.Y()) * 0.5, (a.Z() + b.Z()) * 0.5);
}

static void GetEdgeEndPoints(const TopoDS_Edge& edge, gp_Pnt& pStart, gp_Pnt& pEnd)
{
    Standard_Real f, l;
    Handle(Geom_Curve) c = BRep_Tool::Curve(edge, f, l);
    if (!c.IsNull()) {
        pStart = c->Value(f);
        pEnd = c->Value(l);
        return;
    }
    // 兜底：用顶点
    TopExp_Explorer ex(edge, TopAbs_VERTEX);
    std::vector<gp_Pnt> pts;
    for (; ex.More(); ex.Next()) {
        TopoDS_Vertex v = TopoDS::Vertex(ex.Current());
        pts.push_back(BRep_Tool::Pnt(v));
    }
    if (pts.size() >= 1) pStart = pts.front();
    if (pts.size() >= 2) pEnd = pts.back();
}

// SafeMakeWire：构造截面 Wire 的安全函数，包含端点 snap 与降级策略
static TopoDS_Wire SafeMakeWire(const TopoDS_Edge& lowerEdge,
    const gp_Pnt& baseLowerPnt,
    const gp_Pnt& baseUpperPnt,
    const gp_Pnt& frontUpperPnt,
    double snapTol)
{
    gp_Pnt lowerStart, lowerEnd;
    GetEdgeEndPoints(lowerEdge, lowerStart, lowerEnd);

    gp_Pnt bl = baseLowerPnt;
    gp_Pnt bu = baseUpperPnt;
    gp_Pnt fu = frontUpperPnt;

    // 如果 lowerEnd 与 baseLowerPnt 很接近，用 mid 点替换以避免拓扑不匹配
    if (lowerEnd.Distance(bl) <= snapTol) {
        bl = SnapMid(lowerEnd, bl);
    }
    // 如果 baseUpper 与 frontUpper 很接近，也 snap
    if (bu.Distance(fu) <= snapTol) {
        bu = SnapMid(bu, fu);
    }

    TopoDS_Edge edgeBase = BRepBuilderAPI_MakeEdge(bl, bu);
    TopoDS_Edge edgeUpper = BRepBuilderAPI_MakeEdge(bu, fu);

    // 如果 lowerEnd 很接近 bl，则尝试用 lowerEnd 来构造 base edge 的起点
    if (lowerEnd.Distance(bl) <= snapTol) {
        edgeBase = BRepBuilderAPI_MakeEdge(lowerEnd, bu);
    }

    TopoDS_Wire wire = BRepBuilderAPI_MakeWire(lowerEdge, edgeBase, edgeUpper);

    if (wire.IsNull()) {
        // 降级：把 lowerEdge 用直线近似（首尾点连接），然后再尝试
        TopoDS_Edge e1 = BRepBuilderAPI_MakeEdge(lowerStart, lowerEnd);
        TopoDS_Edge e2 = BRepBuilderAPI_MakeEdge(lowerEnd, bu);
        TopoDS_Edge e3 = BRepBuilderAPI_MakeEdge(bu, fu);
        wire = BRepBuilderAPI_MakeWire(e1, e2, e3);
        if (wire.IsNull()) {
            // 兜底：用两条边连接三个关键点
            TopoDS_Edge ev1 = BRepBuilderAPI_MakeEdge(lowerStart, bu);
            TopoDS_Edge ev2 = BRepBuilderAPI_MakeEdge(bu, fu);
            wire = BRepBuilderAPI_MakeWire(ev1, ev2);
        }
    }
    return wire;
}

// ------------------------------------------------------------------
// 基本函数：读取 Tecplot 风格数据
// ------------------------------------------------------------------
TColgp_Array2OfPnt readWRTecData(int nStreamLine, int nPointsOnStreamLine, const std::string& dataFilePath)
{
    std::ifstream fin(dataFilePath);
    if (!fin.is_open()) {
        std::cerr << "Failed to open dat: " << dataFilePath << std::endl;
        throw std::runtime_error("Failed to open dat file");
    }

    // 跳过前两行（header）
    for (int i = 0; i < 2; ++i) {
        std::string line;
        if (!std::getline(fin, line)) {
            throw std::runtime_error("Unexpected EOF when skipping header");
        }
    }

    std::vector<gp_Pnt> pointsOnSurface;
    double x, y, z, U, V, W, RHO, P, T;
    while (fin >> x >> y >> z >> U >> V >> W >> RHO >> P >> T) {
        pointsOnSurface.emplace_back(x, y, z);
    }
    fin.close();

    size_t expected = static_cast<size_t>(nStreamLine) * static_cast<size_t>(nPointsOnStreamLine);
    if (pointsOnSurface.size() < expected) {
        std::cerr << "Warning: read points fewer than expected: " << pointsOnSurface.size() << " < " << expected << std::endl;
        // 可以选择抛异常或补齐，这里抛异常
        throw std::runtime_error("Insufficient point data in dat file");
    }

    TColgp_Array2OfPnt orderedPointsOnSurface(1, nStreamLine, 1, nPointsOnStreamLine);
    for (int i = 1; i <= nStreamLine; ++i) {
        for (int j = 1; j <= nPointsOnStreamLine; ++j) {
            orderedPointsOnSurface(i, j) = pointsOnSurface[(i - 1) * nPointsOnStreamLine + (j - 1)];
        }
    }
    return orderedPointsOnSurface;
}

// ------------------------------------------------------------------
// 插值生成 Edge
// ------------------------------------------------------------------
TopoDS_Edge makeEdgeByInterpolate(Handle(TColgp_HArray1OfPnt) pntsOnAStreamLine)
{
    GeomAPI_Interpolate interp(pntsOnAStreamLine, Standard_False, 1e-6);
    interp.Perform();
    if (!interp.IsDone()) {
        // 回退：用首末两点直线
        TColgp_Array1OfPnt arr = pntsOnAStreamLine->Array1();
        gp_Pnt p1 = arr(1);
        gp_Pnt pN = arr(arr.Length());
        return BRepBuilderAPI_MakeEdge(p1, pN);
    }
    Handle(Geom_BSplineCurve) curve = interp.Curve();
    return BRepBuilderAPI_MakeEdge(curve);
}

// ------------------------------------------------------------------
// 生成单个截面的 Wire（保持原有函数以兼容旧代码）
// ------------------------------------------------------------------
TopoDS_Wire makeWireOfWRSection(int nPntsOnStreamLine, Handle(TColgp_HArray1OfPnt) pointsOnUpperSL, Handle(TColgp_HArray1OfPnt) pointsOnLowerSL)
{
    TopoDS_Edge anEdgeLower = makeEdgeByInterpolate(pointsOnLowerSL);

    TColgp_Array1OfPnt pointArrayOnLowerSL = pointsOnLowerSL->Array1();
    TColgp_Array1OfPnt pointArrayOnUpperSL = pointsOnUpperSL->Array1();

    gp_Pnt aBaseUpperPnt(pointArrayOnUpperSL(nPntsOnStreamLine).X(), pointArrayOnUpperSL(nPntsOnStreamLine).Y(), pointArrayOnUpperSL(nPntsOnStreamLine).Z());
    gp_Pnt aBaseLowerPnt(pointArrayOnLowerSL(nPntsOnStreamLine).X(), pointArrayOnLowerSL(nPntsOnStreamLine).Y(), pointArrayOnLowerSL(nPntsOnStreamLine).Z());
    TopoDS_Edge anEdgeBase = BRepBuilderAPI_MakeEdge(aBaseLowerPnt, aBaseUpperPnt);

    gp_Pnt aFrontUpperPnt(pointArrayOnUpperSL(1).X(), pointArrayOnUpperSL(1).Y(), pointArrayOnUpperSL(1).Z());
    TopoDS_Edge anEdgeUpper = BRepBuilderAPI_MakeEdge(aBaseUpperPnt, aFrontUpperPnt);

    TopoDS_Wire aWire = BRepBuilderAPI_MakeWire(anEdgeLower, anEdgeBase, anEdgeUpper);
    return aWire;
}

// ------------------------------------------------------------------
// 生成 BRep Shape：支持整体模式与分区模式（double-sweep）
// 当 splitForDoubleSweep = true 时按前 2/3 / 后 1/3 分区生成并尝试 fuse
// ------------------------------------------------------------------
TopoDS_Shape generateWRBRepShape_Internal(int nStreamLine, int nPointsOnStreamLine, TColgp_Array2OfPnt& pointsOnUpper, TColgp_Array2OfPnt& pointsOnLower, bool splitForDoubleSweep)
{
    const double snapTol = 1e-6;
    const double interpTol = 1e-6;

    if (splitForDoubleSweep) {
        // 分区模式
        int splitIndex = static_cast<int>(std::floor(nStreamLine * 2.0 / 3.0));
        if (splitIndex < 2) splitIndex = 2;
        if (splitIndex >= nStreamLine) splitIndex = nStreamLine - 1;

        auto BuildRegion = [&](int startIdx, int endIdx, int type)->TopoDS_Shape {
            BRepOffsetAPI_ThruSections tool(Standard_False, Standard_False, 1.0E-5);
            Handle(TColgp_HArray1OfPnt) pointsOnLowerSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);
            Handle(TColgp_HArray1OfPnt) pointsOnUpperSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);

            for (int j = startIdx; j <= endIdx; ++j) {
                TColgp_Array1OfPnt arrLower(1, nPointsOnStreamLine);
                TColgp_Array1OfPnt arrUpper(1, nPointsOnStreamLine);
                for (int i = 1; i <= nPointsOnStreamLine; ++i) {
                    arrLower.SetValue(i, pointsOnLower(j, i));
                    arrUpper.SetValue(i, pointsOnUpper(j, i));
                    pointsOnLowerSL->SetValue(i, pointsOnLower(j, i));
                    pointsOnUpperSL->SetValue(i, pointsOnUpper(j, i));
                }

                //// 若整条流线退化为点，则直接添加顶点
                //if (IsDegenerateStreamline(arrLower) && IsDegenerateStreamline(arrUpper)) {
                //    TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(arrLower(1));
                //    tool.AddVertex(v);
                //    continue;
                //}

                // 核心改动：如果 j 是最后一条流线，直接添加顶点
                if (j == nStreamLine && splitForDoubleSweep) {

                    // 取最后两条流线关键点
                    gp_Pnt prevLower = pointsOnLower(nStreamLine - 1, nPointsOnStreamLine);
                    gp_Pnt lastLower = pointsOnLower(nStreamLine, 1);
                    gp_Pnt lastUpper = pointsOnUpper(nStreamLine, 1);

                    // 构造短 Edge 来显示尖角
                    TopoDS_Edge tipEdge1 = BRepBuilderAPI_MakeEdge(prevLower, lastLower);
                    TopoDS_Edge tipEdge2 = BRepBuilderAPI_MakeEdge(lastLower, lastUpper);

                    // 将它们加入 ThruSections
                    tool.AddWire(BRepBuilderAPI_MakeWire(tipEdge1, tipEdge2));

                    continue; // 直接跳过其他处理
                }

                // 先生成下表面边（插值或回退）
                TopoDS_Edge anEdgeLower;
                GeomAPI_Interpolate interp(pointsOnLowerSL, Standard_False, interpTol);
                interp.Perform();
                if (!interp.IsDone()) {
                    // 降级：用首末点直线
                    anEdgeLower = BRepBuilderAPI_MakeEdge(pointsOnLower(j, 1), pointsOnLower(j, nPointsOnStreamLine));
                }
                else {
                    anEdgeLower = BRepBuilderAPI_MakeEdge(interp.Curve());
                }

                gp_Pnt baseUpper(pointsOnUpper(j, nPointsOnStreamLine));
                gp_Pnt baseLower(pointsOnLower(j, nPointsOnStreamLine));
                gp_Pnt frontUpper(pointsOnUpper(j, 1));

                TopoDS_Wire wire = SafeMakeWire(anEdgeLower, baseLower, baseUpper, frontUpper, snapTol);
                if (!wire.IsNull()) tool.AddWire(wire);
                else std::cerr << "Warning: null wire at streamline " << j << std::endl;
            }

            if (type) {
                gp_Pnt tipPnt(pointsOnLower(nStreamLine, 1).X(),
                    pointsOnLower(nStreamLine, 1).Y(),
                    pointsOnLower(nStreamLine, 1).Z());
                TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(tipPnt);
                tool.AddVertex(v);
            }

            tool.CheckCompatibility(Standard_True);
            return tool.Shape();
            };

        TopoDS_Shape region1 = BuildRegion(1, splitIndex, 0);
        TopoDS_Shape region2 = BuildRegion(splitIndex + 1, nStreamLine - 1, 1);

        // 尝试 fuse
        BRepAlgoAPI_Fuse fuse(region1, region2);
        fuse.Build();
        if (!fuse.IsDone()) {
            std::cerr << "Fuse failed - returning compound." << std::endl;
            TopoDS_Compound comp;
            BRep_Builder builder;
            builder.MakeCompound(comp);
            builder.Add(comp, region1);
            builder.Add(comp, region2);
            return comp;
        }
        return fuse.Shape();
    }

    if (!splitForDoubleSweep) {
        BRepOffsetAPI_ThruSections tool(Standard_False, Standard_False, 1.0E-5);
        Handle(TColgp_HArray1OfPnt) pointsOnLowerSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);
        Handle(TColgp_HArray1OfPnt) pointsOnUpperSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);
        for (int j = 1; j <= nStreamLine - 1; ++j) {
            for (int i = 1; i <= nPointsOnStreamLine; ++i) {
                pointsOnLowerSL->SetValue(i, pointsOnLower(j, i));
                pointsOnUpperSL->SetValue(i, pointsOnUpper(j, i));
            }
            TopoDS_Wire aWire = makeWireOfWRSection(nPointsOnStreamLine, pointsOnUpperSL, pointsOnLowerSL);
            if (!aWire.IsNull()) tool.AddWire(aWire);
        }
        gp_Pnt tipPnt(pointsOnLower(nStreamLine, 1).X(), pointsOnLower(nStreamLine, 1).Y(), pointsOnLower(nStreamLine, 1).Z());
        TopoDS_Vertex aVertex = BRepBuilderAPI_MakeVertex(tipPnt);
        tool.AddVertex(aVertex);
        tool.CheckCompatibility(Standard_False);

        TopoDS_Shape waveRiderShape = tool.Shape();

        return waveRiderShape;

    }
    
}

// 兼容旧接口：提供带 split 参数的外壳函数
TopoDS_Shape generateWRBRepShape(int nStreamLine, int nPointsOnStreamLine, TColgp_Array2OfPnt pointsOnUpper, TColgp_Array2OfPnt pointsOnLower, bool splitForDoubleSweep)
{
    // 把参数按引用传入内部实现以节约拷贝
    return generateWRBRepShape_Internal(nStreamLine, nPointsOnStreamLine, pointsOnUpper, pointsOnLower, splitForDoubleSweep);
}

// 旧签名保留（默认不分区）
TopoDS_Shape generateWRBRepShape(int nStreamLine, int nPointsOnStreamLine, TColgp_Array2OfPnt pointsOnUpper, TColgp_Array2OfPnt pointsOnLower)
{
    return generateWRBRepShape(nStreamLine, nPointsOnStreamLine, pointsOnUpper, pointsOnLower, false);
}

// 导出 IGES
Standard_Boolean exchangeWRBRepToIGES(TopoDS_Shape waveRiderShape, Standard_CString igesFilePath)
{
    IGESControl_Controller::Init();
    IGESControl_Writer writer("MM", 0);
    writer.AddShape(waveRiderShape);
    return writer.Write(igesFilePath);
}

// 导出 STEP
void exchangeWRBRepToSTEP(TopoDS_Shape waveRiderShape, Standard_CString stepFilePath)
{
    STEPControl_Writer writer;
    writer.Transfer(waveRiderShape, STEPControl_ManifoldSolidBrep);
    writer.Write(stepFilePath);
}

// UI 层调用示例：把 QString 转为 std::string 并根据 typeCombo 决定是否分区
TopoDS_Shape wrShapeFromDat(const QString& lowerDat, const QString& upperDat, int nStreamLine, int nPointsOnStreamLine, int typeComboIndex)
{
    std::string upperDataFilePath = upperDat.toLocal8Bit().data();
    std::string lowerDataFilePath = lowerDat.toLocal8Bit().data();

    TColgp_Array2OfPnt pointsOnUpper = readWRTecData(nStreamLine, nPointsOnStreamLine, upperDataFilePath);
    TColgp_Array2OfPnt pointsOnLower = readWRTecData(nStreamLine, nPointsOnStreamLine, lowerDataFilePath);

    // -----------------------------
    // 单后掠角特殊处理 (typeComboIndex == 3)
    // -----------------------------
    if (typeComboIndex == 3)
    {
        // 计算前 2/3 流线数量
        int reducedStreamLine = static_cast<int>(std::floor(nStreamLine * 2.0 / 3.0));
        if (reducedStreamLine < 2) reducedStreamLine = 2;
        if (reducedStreamLine > nStreamLine) reducedStreamLine = nStreamLine;

        // === 仅读取前 2/3 流线点 ===
        std::ifstream finU(upperDataFilePath);
        std::ifstream finL(lowerDataFilePath);
        if (!finU.is_open() || !finL.is_open()) {
            std::cerr << "Failed to open upper/lower dat." << std::endl;
            throw std::runtime_error("Failed to open dat file");
        }

        // 跳过表头 2 行
        std::string dummy;
        for (int i = 0; i < 2; ++i) {
            std::getline(finU, dummy);
            std::getline(finL, dummy);
        }

        int totalReadPts = reducedStreamLine * nPointsOnStreamLine;
        std::vector<gp_Pnt> upperPts, lowerPts;
        upperPts.reserve(totalReadPts);
        lowerPts.reserve(totalReadPts);

        double x, y, z, U, V, W, RHO, P, T;

        for (int idx = 0; idx < totalReadPts; ++idx)
        {
            if (!(finU >> x >> y >> z >> U >> V >> W >> RHO >> P >> T)) break;
            upperPts.emplace_back(x, y, z);
        }

        for (int idx = 0; idx < totalReadPts; ++idx)
        {
            if (!(finL >> x >> y >> z >> U >> V >> W >> RHO >> P >> T)) break;
            lowerPts.emplace_back(x, y, z);
        }

        finU.close();
        finL.close();

        // === 构造数组结构 ===
        TColgp_Array2OfPnt pointsOnUpper(1, reducedStreamLine, 1, nPointsOnStreamLine);
        TColgp_Array2OfPnt pointsOnLower(1, reducedStreamLine, 1, nPointsOnStreamLine);

        for (int i = 1; i <= reducedStreamLine; ++i) {
            for (int j = 1; j <= nPointsOnStreamLine; ++j) {
                int idx = (i - 1) * nPointsOnStreamLine + (j - 1);
                pointsOnUpper(i, j) = upperPts[idx];
                pointsOnLower(i, j) = lowerPts[idx];
            }
        }

        // === 使用普通 shape 构造 ===
        BRepOffsetAPI_ThruSections tool(Standard_False, Standard_False, 1.0E-5);
        Handle(TColgp_HArray1OfPnt) ptsLowerSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);
        Handle(TColgp_HArray1OfPnt) ptsUpperSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);

        for (int j = 1; j <= reducedStreamLine - 1; ++j)
        {
            for (int i = 1; i <= nPointsOnStreamLine; ++i) {
                ptsLowerSL->SetValue(i, pointsOnLower(j, i));
                ptsUpperSL->SetValue(i, pointsOnUpper(j, i));
            }
            TopoDS_Wire w = makeWireOfWRSection(nPointsOnStreamLine, ptsUpperSL, ptsLowerSL);
            if (!w.IsNull()) tool.AddWire(w);
        }

        // === 在最后一条流线添加尖端顶点 ===
        gp_Pnt tipPnt(pointsOnLower(reducedStreamLine, 1).X(),
            pointsOnLower(reducedStreamLine, 1).Y(),
            pointsOnLower(reducedStreamLine, 1).Z());
        TopoDS_Vertex v = BRepBuilderAPI_MakeVertex(tipPnt);
        tool.AddVertex(v);

        tool.CheckCompatibility(Standard_False);
        return tool.Shape();
    }

    bool splitMode = (typeComboIndex == 4); // 当 typeCombo->currentIndex() == 4 时启用双后掠分区逻辑

    TopoDS_Shape waveRiderShape = generateWRBRepShape(nStreamLine, nPointsOnStreamLine, pointsOnUpper, pointsOnLower, splitMode);
    return waveRiderShape;
}

// End of file