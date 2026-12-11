// Offline-only reference methods preserved from igtl_qmesh.cpp; see README.md.
#include "GsmGeometry.h"
#include <cstring>

bool LegacyGsmMesh::LoadGSM(FILE * chunk){

    if( chunk != NULL ){

        char oneline[255];

        //Get Tile DB summary
        fgets(oneline, 255, chunk);

        //Make sure this is the right file
        if(!strcmp("IGTL_GSMV1.0",oneline)){

            return false;
        }

        unsigned int t = 0;
        fread(&t, sizeof(unsigned int), 1, chunk);//Number of verticies
        m_verticies.resize(t);

        float speedup[8];

        //Write all verticies
        unsigned int i = 0;
        while( i < t){

            //Read vertex
            fread(speedup, sizeof(float), 8, chunk);

            //fread(&m_dv.m_x, sizeof(float), 1, chunk);
            //fread(&m_dv.m_y, sizeof(float), 1, chunk);
            //fread(&m_dv.m_z, sizeof(float), 1, chunk);
            //fread(&m_dv.m_nx, sizeof(float), 1, chunk);
            //fread(&m_dv.m_ny, sizeof(float), 1, chunk);
            //fread(&m_dv.m_nz, sizeof(float), 1, chunk);
            //fread(&m_dv.m_u, sizeof(float), 1, chunk);
            //fread(&m_dv.m_v, sizeof(float), 1, chunk);

            m_dv.m_x = speedup[0];
            m_dv.m_y = speedup[1];
            m_dv.m_z = speedup[2];
            m_dv.m_nx = speedup[3];
            m_dv.m_ny = speedup[4];
            m_dv.m_nz = speedup[5];
            m_dv.m_u = speedup[6];
            m_dv.m_v = speedup[7];

            if( m_verticies.size() > i ){

                m_verticies[i] = m_dv;
            }else{

                m_verticies.push_back( m_dv );
            }

            i++;
        }

        fread(&t, sizeof(unsigned int), 1, chunk);//Number of triangles
        m_triangles.resize(t);

        //Read all triangles
        i = 0;
        while( i < t){

            //Read triangle
            fread(&m_dt.m_v1, sizeof(unsigned int), 1, chunk);
            fread(&m_dt.m_v2, sizeof(unsigned int), 1, chunk);
            fread(&m_dt.m_v3, sizeof(unsigned int), 1, chunk);

            fread(speedup, sizeof(float), 6, chunk);

            m_dt.m_fx = speedup[0];
            m_dt.m_fy = speedup[1];
            m_dt.m_fz = speedup[2];
            m_dt.m_r = speedup[3];
            m_dt.m_g = speedup[4];
            m_dt.m_b = speedup[5];

            //fread(&m_dt.m_fx, sizeof(float), 1, chunk);
            //fread(&m_dt.m_fy, sizeof(float), 1, chunk);
            //fread(&m_dt.m_fz, sizeof(float), 1, chunk);
            //fread(&m_dt.m_r, sizeof(float), 1, chunk);
            //fread(&m_dt.m_g, sizeof(float), 1, chunk);
            //fread(&m_dt.m_b, sizeof(float), 1, chunk);

            fread(&m_dt.m_mat, sizeof(unsigned int), 1, chunk);

            if( m_triangles.size() > i ){

                m_triangles[i] = m_dt;
            }else{

                m_triangles.push_back( m_dt );
            }

            i++;
        }

        if( feof(chunk) ){
            return true;
        }

        fread(&t, sizeof(unsigned int), 1, chunk);//Number of edges
        m_edges.resize(t);

        if( feof(chunk) ){
            return true;
        }

        //Read all edges
        i = 0;
        while( i < t){

            //Save edge
            fread(&m_de.m_v1, sizeof(unsigned int), 1, chunk);
            fread(&m_de.m_v2, sizeof(unsigned int), 1, chunk);

            fread(speedup, sizeof(float), 6, chunk);

            m_de.m_nx = speedup[0];
            m_de.m_ny = speedup[1];
            m_de.m_nz = speedup[2];
            m_de.m_r = speedup[3];
            m_de.m_g = speedup[4];
            m_de.m_b = speedup[5];

            fread(&m_de.m_flag, sizeof(unsigned int), 1, chunk);

            if( m_edges.size() > i ){

                m_edges[i] = m_de;
            }else{

                m_edges.push_back( m_de );
            }

            i++;
        }

        return true;
    }
    return false;
}

Geometry LegacyGsmMesh::CreateTriangleGeometry() const {
    Geometry geometry;
    geometry.topology = PrimitiveTopology::TRIANGLES;
    geometry.hasNormals = true;
    geometry.hasTextureCoordinates = true;
    geometry.vertices.reserve(m_triangles.size() * 3);

    for (const igtl_QGLTriangle& triangle : m_triangles) {
        const unsigned int indices[] = {triangle.m_v1, triangle.m_v2, triangle.m_v3};
        for (const unsigned int index : indices) {
            const igtl_QGLVertex& vertex = m_verticies[index];
            geometry.vertices.push_back({
                vertex.m_x, vertex.m_y, vertex.m_z,
                vertex.m_u, vertex.m_v,
                vertex.m_nx, vertex.m_ny, vertex.m_nz
            });
        }
    }

    return geometry;
}

Geometry LegacyGsmMesh::CreateTriangleExtrudedGeometry(float amount) const {
    Geometry geometry;
    geometry.topology = PrimitiveTopology::TRIANGLES;
    geometry.hasNormals = true;
    geometry.hasTextureCoordinates = true;
    geometry.vertices.reserve(m_triangles.size() * 3);

    // Legacy "extrusion" only offsets each original face along its facet
    // normal. It does not create a back surface or connecting side faces.
    for (const igtl_QGLTriangle& triangle : m_triangles) {
        const unsigned int indices[] = {triangle.m_v1, triangle.m_v2, triangle.m_v3};
        for (const unsigned int index : indices) {
            const igtl_QGLVertex& vertex = m_verticies[index];
            geometry.vertices.push_back({
                vertex.m_x + amount * triangle.m_fx,
                vertex.m_y + amount * triangle.m_fy,
                vertex.m_z + amount * triangle.m_fz,
                vertex.m_u, vertex.m_v,
                vertex.m_nx, vertex.m_ny, vertex.m_nz
            });
        }
    }

    return geometry;
}
