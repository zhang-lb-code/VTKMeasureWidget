cmake_minimum_required(VERSION 3.12 FATAL_ERROR)
project(VTKLengthMeasure LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 5.12 REQUIRED COMPONENTS Widgets)
find_package(VTK 9.0 REQUIRED COMPONENTS
  CommonCore
  CommonDataModel
  FiltersGeneral
  FiltersSources
  ImagingSources
  InteractionImage
  InteractionStyle
  InteractionWidgets
  RenderingAnnotation
  RenderingCore
  RenderingOpenGL2
  RenderingUI
  GUISupportQt
)

add_executable(LengthMeasureDemo
  main.cpp
  vtkLengthMeasureWidget.cpp
  vtkLengthMeasureWidget.h
  vtkLengthMeasureRepresentation.cpp
  vtkLengthMeasureRepresentation.h
  vtkAngleMeasureWidget.cpp
  vtkAngleMeasureWidget.h
  vtkAngleMeasureRepresentation.cpp
  vtkAngleMeasureRepresentation.h
  vtkHUMeasureWidget.cpp
  vtkHUMeasureWidget.h
  vtkHUMeasureRepresentation.cpp
  vtkHUMeasureRepresentation.h
)

target_link_libraries(LengthMeasureDemo PRIVATE Qt5::Widgets ${VTK_LIBRARIES})

if(COMMAND vtk_module_autoinit)
  vtk_module_autoinit(
    TARGETS LengthMeasureDemo
    MODULES ${VTK_LIBRARIES}
  )
endif()
