// ��tecplot��ʽ���ļ��ж�ȡ�������ݣ���ת����IGES

#include <BRep_Tool.hxx>

#include <BRepAlgoAPI_Fuse.hxx>

#include <BRepBuilderAPI_MakeVertex.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_Transform.hxx>

#include <BRepFilletAPI_MakeFillet.hxx>

#include <BRepLib.hxx>

#include <BRepOffsetAPI_MakeThickSolid.hxx>
#include <BRepOffsetAPI_ThruSections.hxx>

#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>

#include <GC_MakeArcOfCircle.hxx>
#include <GC_MakeSegment.hxx>

#include <GCE2d_MakeSegment.hxx>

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

#include <Geom_CylindricalSurface.hxx>
#include <Geom_Plane.hxx>
#include <Geom_Surface.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <Geom_Line.hxx>

#include <GeomAPI_Interpolate.hxx>
#include <GeomAPI_PointsToBSplineSurface.hxx>

#include <Geom2d_Ellipse.hxx>
#include <Geom2d_TrimmedCurve.hxx>

#include <TopExp_Explorer.hxx>

#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#include <TopoDS_Shape.hxx>
#include <TopoDS_Compound.hxx>

#include <IGESControl_Controller.hxx> 
#include <IGESControl_Writer.hxx> 

#include <STEPControl_Controller.hxx> 
#include <STEPControl_Writer.hxx> 

// for points cloud
#include <vector>
#include <TColgp_Array2OfPnt.hxx>
#include <iostream>
#include <fstream>
#include <string>

TColgp_Array2OfPnt readWRTecData(int nStreamLine, int nPointsOnStreamLine, std::string dataFilePath);

TopoDS_Edge makeEdgeByInterpolate(Handle(TColgp_HArray1OfPnt) pntsOnAStreamLine);

TopoDS_Wire makeWireOfWRSection(int nPntsOnStreamLine, Handle(TColgp_HArray1OfPnt) pointsOnUpperSL, Handle(TColgp_HArray1OfPnt) pointsOnLowerSL);

TopoDS_Shape generateWRBRepShape(int nStreamLine, int nPointsOnStreamLine, TColgp_Array2OfPnt pointsOnUpper, TColgp_Array2OfPnt pointsOnLower);

Standard_Boolean exchangeWRBRepToIGES(TopoDS_Shape waveRiderShape, Standard_CString igesFilePath);

void exchangeWRBRepToSTEP(TopoDS_Shape waveRiderShape, Standard_CString stepFilePath);

TColgp_Array2OfPnt readWRTecData(int nStreamLine, int nPointsOnStreamLine, std::string dataFilePath)
{
	// ��ȡtecplot�ļ�
	std::ifstream fin(dataFilePath);
	if (!fin.is_open())
	{
		std::cerr << "Failed to open dat" << std::endl;
		exit(1);
	}

	// ��������
	for (int i = 0; i < 2; ++i) {
		std::string line;
		if (!std::getline(fin, line)) {
			std::cerr << "Error reading line from file." << std::endl;
			exit(1);
		}
	}

	std::vector<gp_Pnt> pointsOnSurface; // �洢�������ݵ�����
	double x, y, z, U, V, W, RHO, P, T;  //��ȡÿ��������꣬����ı�����ʹ��
	while (fin >> x >> y >> z >> U >> V >> W >> RHO >> P >> T)
	{
		//std::cout << x << y << z << std::endl;
		pointsOnSurface.push_back(gp_Pnt(x, y, z));
	}
	fin.close();

	// ����������ת��Ϊ OCCT �����ݽṹ
	//int nPnts = pointsOnSurface.size(); // �������
	//int nStreamLine = 50;     // ������������ߵ�������J��
	//int nPntsOnStreamLine = nPnts / nStreamLine;  // ���������ÿ�������ϵĵ�����I��
	std::cout << nPointsOnStreamLine << std::endl;

	TColgp_Array2OfPnt orderedPointsOnSurface(1, nStreamLine, 1, nPointsOnStreamLine); // ����һ����ά�������洢��

	int i, j;  // ��ά��������
	for (i = 1; i <= nStreamLine; i++)
	{
		for (j = 1; j <= nPointsOnStreamLine; j++)
		{
			orderedPointsOnSurface(i, j) = pointsOnSurface[(i - 1) * nPointsOnStreamLine + j - 1]; // ��ÿ����������и��Ƶ�������
		}
	}

	return orderedPointsOnSurface;
}

TopoDS_Edge makeEdgeByInterpolate(Handle(TColgp_HArray1OfPnt) pntsOnAStreamLine)
{
	// ����һ�������ϵĵ㣬��ֵ���ߣ���ȡB��������
	// 
	//GeomAPI_Interpolate aStreamLine_interp(pntsOnAStreamLine, Standard_False, Precision::Confusion());
	GeomAPI_Interpolate aStreamLine_interp(pntsOnAStreamLine, Standard_False, 1.e-6);
	aStreamLine_interp.Perform();
	Handle(Geom_BSplineCurve) aFittedStreamLine = aStreamLine_interp.Curve();
	TopoDS_Edge anEdge = BRepBuilderAPI_MakeEdge(aFittedStreamLine);
	return anEdge;
}

TopoDS_Wire makeWireOfWRSection(int nPntsOnStreamLine, Handle(TColgp_HArray1OfPnt) pointsOnUpperSL, Handle(TColgp_HArray1OfPnt) pointsOnLowerSL)
{
	// ���ݶ�Ӧ���������ߴ������棨�±������ߣ��������ߣ��ϱ���������ɣ���ת����TopoDS_Wire���
	// 
	// edge of lower suface
	TopoDS_Edge anEdgeLower = makeEdgeByInterpolate(pointsOnLowerSL);

	// edge of base
	TColgp_Array1OfPnt pointArrayOnLowerSL = pointsOnLowerSL->Array1();
	TColgp_Array1OfPnt pointArrayOnUpperSL = pointsOnUpperSL->Array1();
	gp_Pnt aBaseUpperPnt(pointArrayOnUpperSL(nPntsOnStreamLine).X(), 
						 pointArrayOnUpperSL(nPntsOnStreamLine).Y(), 
						 pointArrayOnUpperSL(nPntsOnStreamLine).Z());   // �ϱ������һ����
	gp_Pnt aBaseLowerPnt(pointArrayOnLowerSL(nPntsOnStreamLine).X(), 
						 pointArrayOnLowerSL(nPntsOnStreamLine).Y(), 
						 pointArrayOnLowerSL(nPntsOnStreamLine).Z());   // �±������һ����
	TopoDS_Edge anEdgeBase = BRepBuilderAPI_MakeEdge(aBaseLowerPnt, aBaseUpperPnt);

	// edge of uper surface����ǰ�㷨�У������߶���ֱ�ߣ����ֱ����λ����
	gp_Pnt aFrontUpperPnt(pointArrayOnUpperSL(1).X(), pointArrayOnUpperSL(1).Y(), pointArrayOnUpperSL(1).Z()); // �ϱ����һ����
	TopoDS_Edge anEdgeUpper = BRepBuilderAPI_MakeEdge(aBaseUpperPnt, aFrontUpperPnt);;
	TopoDS_Wire aWire = BRepBuilderAPI_MakeWire(anEdgeLower, anEdgeBase, anEdgeUpper);
	return aWire;
}

TopoDS_Shape generateWRBRepShape(int nStreamLine, int nPointsOnStreamLine, TColgp_Array2OfPnt pointsOnUpper, TColgp_Array2OfPnt pointsOnLower)
{
	// ��һϵ�н��棬���������ҡ��ϵĵ㴴��TopoDS_Shape
	//
	BRepOffsetAPI_ThruSections aTool(Standard_False,Standard_False,1.0E-5);  // �½�ThruSections�࣬False��ʾshape�����
	//Standard_Integer uMaxDeg = 5;
	//aTool.SetMaxDegree(uMaxDeg);
	//aTool.u
	//aTool.SetSmoothing(Standard_True);
	//aTool.UseSmoothing();

	Handle(TColgp_HArray1OfPnt) pointsOnLowerSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);  // ��ֵ�±��������
	Handle(TColgp_HArray1OfPnt) pointsOnUpperSL = new TColgp_HArray1OfPnt(1, nPointsOnStreamLine);  // �����ϱ��������
	for (int j = 1; j <= nStreamLine - 1; j++) // ���һ������Ϊһ���㣬��������Ϊvertex
	{
		// �����±���ĵ㣬ת��TColgp_HArray1OfPnt�����ڲ�ֵ
		for (int i = 1; i <= nPointsOnStreamLine; i++) // ÿ�������ϵĵ�
		{
			pointsOnLowerSL->SetValue(i, pointsOnLower(j, i));
			pointsOnUpperSL->SetValue(i, pointsOnUpper(j, i));
		}

		// �ϱ���ֻ��Ҫ��һ�������һ����

		TopoDS_Wire aWire = makeWireOfWRSection(nPointsOnStreamLine, pointsOnUpperSL, pointsOnLowerSL);
		aTool.AddWire(aWire);
	}

	// ���һ������Ϊ����Ϊ0�����ߣ�����TopoDS_Vertex
	gp_Pnt tipPnt(pointsOnLower(nStreamLine, 1).X(), pointsOnLower(nStreamLine, 1).Y(), pointsOnLower(nStreamLine, 1).Z());
	TopoDS_Vertex aVertex = BRepBuilderAPI_MakeVertex(tipPnt);

	aTool.AddVertex(aVertex);
	aTool.CheckCompatibility(Standard_False);  // ��֪��ʲô����

	// ��֪����û�и߾��ȵĽ�ģ����
	TopoDS_Shape waveRiderShape = aTool.Shape();

	return waveRiderShape;
}

Standard_Boolean exchangeWRBRepToIGES(TopoDS_Shape waveRiderShape, Standard_CString igesFilePath)
{
	// ��TopoDS_shapeת����iges�������

	IGESControl_Controller::Init();   // 
	IGESControl_Writer ICW("MM", 0);  // ��λ
	
	ICW.AddShape(waveRiderShape);
	Standard_Boolean OK = ICW.Write(igesFilePath);
	
	return OK;
}

void exchangeWRBRepToSTEP(TopoDS_Shape waveRiderShape, Standard_CString stepFilePath)
{
	// ��TopoDS_shapeת����step�������

	STEPControl_Writer writer;   // 
	writer.Transfer(waveRiderShape, STEPControl_ManifoldSolidBrep);
	// Translates TopoDS_Shape into manifold_solid_brep entity 
	writer.Write(stepFilePath);
	// writes the resulting entity in the STEP file 
}

TopoDS_Shape writeWaveRiderToIGES(void)
{
	// ���ĸ�������������Ҫ���õ�
	int nStreamLine = 40;
	int nPointsOnStreamLine = 100;

	std::string upperDataFilePath = "G:\\00-code\\00-waverider\\waveriderGUI_OCCT\\testFile\\lower.dat";
	std::string lowerDataFilePath = "G:\\00-code\\00-waverider\\waveriderGUI_OCCT\\testFile\\upper.dat";
	
	// read data from upper.dat and lower.dat in Tecplot format
	TColgp_Array2OfPnt pointsOnUpper = readWRTecData(nStreamLine, nPointsOnStreamLine, upperDataFilePath);
	TColgp_Array2OfPnt pointsOnLower = readWRTecData(nStreamLine, nPointsOnStreamLine, lowerDataFilePath);

	// transfer points to TopoDS_Shape using thruSections
	TopoDS_Shape waveRiderShape = generateWRBRepShape(nStreamLine, nPointsOnStreamLine, pointsOnUpper, pointsOnLower);

	/* ��ʱ��������ⲿ��
	// exchange BRepShape to IGES
	Standard_CString igesFilePath = "G:\\00-code\\pointCloudToIGES\\waveRider.igs";
	Standard_Boolean OK = exchangeWRBRepToIGES(waveRiderShape, igesFilePath);

	// exchange BRepShape to STEP
	Standard_CString stepFilePath = "G:\\00-code\\pointCloudToIGES\\waveRider.stp";
	exchangeWRBRepToSTEP(waveRiderShape, stepFilePath);
	*/

	return waveRiderShape;
}