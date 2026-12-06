#
# Generated Makefile - do not edit!
#
# Edit the Makefile in the project folder instead (../Makefile). Each target
# has a -pre and a -post target defined where you can add customized code.
#
# This makefile implements configuration specific macros and targets.


# Environment
MKDIR=mkdir
CP=cp
GREP=grep
NM=nm
CCADMIN=CCadmin
RANLIB=ranlib
CC=gcc
CCC=g++
CXX=g++
FC=gfortran
AS=as

# Macros
CND_PLATFORM=GNU-Linux-x86
CND_CONF=Debug
CND_DISTDIR=dist
CND_BUILDDIR=build

# Include project Makefile
include Makefile

# Object Directory
OBJECTDIR=${CND_BUILDDIR}/${CND_CONF}/${CND_PLATFORM}

# Object Files
OBJECTFILES= \
	${OBJECTDIR}/src/MeshFace.o \
	${OBJECTDIR}/src/Scene.o \
	${OBJECTDIR}/src/MeshTFaceList.o \
	${OBJECTDIR}/src/Camera.o \
	${OBJECTDIR}/src/LoaderASE.o \
	${OBJECTDIR}/src/MeshTface.o \
	${OBJECTDIR}/src/LightObject.o \
	${OBJECTDIR}/src/Mesh.o \
	${OBJECTDIR}/src/TextureUVW.o \
	${OBJECTDIR}/src/MeshTVertList.o \
	${OBJECTDIR}/src/GeomObject.o \
	${OBJECTDIR}/src/AnimObject.o \
	${OBJECTDIR}/src/Lighting.o \
	${OBJECTDIR}/src/ImageGL.o \
	${OBJECTDIR}/src/MeshFaceNormal.o \
	${OBJECTDIR}/src/Triangle.o \
	${OBJECTDIR}/src/MapDiffuse.o \
	${OBJECTDIR}/src/MeshVertexNormal.o \
	${OBJECTDIR}/src/Material.o \
	${OBJECTDIR}/src/SubMaterial.o \
	${OBJECTDIR}/src/DrawGL.o \
	${OBJECTDIR}/src/App.o \
	${OBJECTDIR}/src/3DMath.o \
	${OBJECTDIR}/src/Vertex.o \
	${OBJECTDIR}/src/ColorRGB.o


# C Compiler Flags
CFLAGS=

# CC Compiler Flags
CCFLAGS=
CXXFLAGS=

# Fortran Compiler Flags
FFLAGS=

# Assembler Flags
ASFLAGS=

# Link Libraries and Options
LDLIBSOPTIONS=

# Build Targets
.build-conf: ${BUILD_SUBPROJECTS}
	"${MAKE}"  -f nbproject/Makefile-${CND_CONF}.mk ${CND_DISTDIR}/${CND_CONF}/${CND_PLATFORM}/gens3

${CND_DISTDIR}/${CND_CONF}/${CND_PLATFORM}/gens3: ${OBJECTFILES}
	${MKDIR} -p ${CND_DISTDIR}/${CND_CONF}/${CND_PLATFORM}
	${LINK.cc} -lSDL -lGL -lGLU -o ${CND_DISTDIR}/${CND_CONF}/${CND_PLATFORM}/gens3 ${OBJECTFILES} ${LDLIBSOPTIONS} 

${OBJECTDIR}/src/MeshFace.o: src/MeshFace.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MeshFace.o src/MeshFace.cpp

${OBJECTDIR}/src/Scene.o: src/Scene.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Scene.o src/Scene.cpp

${OBJECTDIR}/src/MeshTFaceList.o: src/MeshTFaceList.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MeshTFaceList.o src/MeshTFaceList.cpp

${OBJECTDIR}/src/Camera.o: src/Camera.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Camera.o src/Camera.cpp

${OBJECTDIR}/src/LoaderASE.o: src/LoaderASE.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/LoaderASE.o src/LoaderASE.cpp

${OBJECTDIR}/src/MeshTface.o: src/MeshTface.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MeshTface.o src/MeshTface.cpp

${OBJECTDIR}/src/LightObject.o: src/LightObject.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/LightObject.o src/LightObject.cpp

${OBJECTDIR}/src/Mesh.o: src/Mesh.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Mesh.o src/Mesh.cpp

${OBJECTDIR}/src/TextureUVW.o: src/TextureUVW.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/TextureUVW.o src/TextureUVW.cpp

${OBJECTDIR}/src/MeshTVertList.o: src/MeshTVertList.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MeshTVertList.o src/MeshTVertList.cpp

${OBJECTDIR}/src/GeomObject.o: src/GeomObject.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/GeomObject.o src/GeomObject.cpp

${OBJECTDIR}/src/AnimObject.o: src/AnimObject.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/AnimObject.o src/AnimObject.cpp

${OBJECTDIR}/src/Lighting.o: src/Lighting.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Lighting.o src/Lighting.cpp

${OBJECTDIR}/src/ImageGL.o: src/ImageGL.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/ImageGL.o src/ImageGL.cpp

${OBJECTDIR}/src/MeshFaceNormal.o: src/MeshFaceNormal.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MeshFaceNormal.o src/MeshFaceNormal.cpp

${OBJECTDIR}/src/Triangle.o: src/Triangle.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Triangle.o src/Triangle.cpp

${OBJECTDIR}/src/MapDiffuse.o: src/MapDiffuse.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MapDiffuse.o src/MapDiffuse.cpp

${OBJECTDIR}/src/MeshVertexNormal.o: src/MeshVertexNormal.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/MeshVertexNormal.o src/MeshVertexNormal.cpp

${OBJECTDIR}/src/Material.o: src/Material.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Material.o src/Material.cpp

${OBJECTDIR}/src/SubMaterial.o: src/SubMaterial.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/SubMaterial.o src/SubMaterial.cpp

${OBJECTDIR}/src/DrawGL.o: src/DrawGL.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/DrawGL.o src/DrawGL.cpp

${OBJECTDIR}/src/App.o: src/App.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/App.o src/App.cpp

${OBJECTDIR}/src/3DMath.o: src/3DMath.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/3DMath.o src/3DMath.cpp

${OBJECTDIR}/src/Vertex.o: src/Vertex.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/Vertex.o src/Vertex.cpp

${OBJECTDIR}/src/ColorRGB.o: src/ColorRGB.cpp 
	${MKDIR} -p ${OBJECTDIR}/src
	${RM} $@.d
	$(COMPILE.cc) -g -Wall -MMD -MP -MF $@.d -o ${OBJECTDIR}/src/ColorRGB.o src/ColorRGB.cpp

# Subprojects
.build-subprojects:

# Clean Targets
.clean-conf: ${CLEAN_SUBPROJECTS}
	${RM} -r ${CND_BUILDDIR}/${CND_CONF}
	${RM} ${CND_DISTDIR}/${CND_CONF}/${CND_PLATFORM}/gens3

# Subprojects
.clean-subprojects:

# Enable dependency checking
.dep.inc: .depcheck-impl

include .dep.inc
