#pragma once

#include "Geometry.h"
#include <cstdio>
#include <vector>

//Vertex (Point in space)
class igtl_QGLVertex{
public:
    float m_x,m_y,m_z;
    float m_nx,m_ny,m_nz;
    float m_u,m_v;
};

//Edge (2 connected verticies)
class igtl_QGLEdge{
public:
    float m_v1,m_v2;
    float m_nx,m_ny,m_nz;
    float m_r,m_g,m_b;
    unsigned int m_flag;
};

//Triangle (3 connected verticies)
class igtl_QGLTriangle{
public:
    unsigned int m_v1,m_v2,m_v3;
    float m_fx,m_fy,m_fz;
    float m_r,m_g,m_b;
    unsigned int m_mat;
};

// Trusted historical inputs only, validated by export_models.py before use.
class LegacyGsmMesh
{
public:
    bool LoadGSM(FILE* chunk);
    Geometry CreateTriangleGeometry() const;
    Geometry CreateTriangleExtrudedGeometry(float amount) const;

private:
    std::vector<igtl_QGLVertex> m_verticies;
    std::vector<igtl_QGLTriangle> m_triangles;
    std::vector<igtl_QGLEdge> m_edges;
    igtl_QGLVertex m_dv;
    igtl_QGLTriangle m_dt;
    igtl_QGLEdge m_de;
};
