#ifndef vtkHUMeasureRepresentation_h
#define vtkHUMeasureRepresentation_h

#include "vtkWidgetRepresentation.h"
#include "vtkSmartPointer.h"

#include <string>

class vtkActor2D;
class vtkEllipseArcSource;
class vtkPointHandleRepresentation2D;
class vtkPolyDataMapper2D;
class vtkTextActor;
class vtkViewport;
class vtkWindow;

/**
 * Elliptical ROI representation for HU statistics.
 *
 * The ROI is stored by two world-space corner points. On rendering, the
 * corners are projected to display coordinates and an ellipse is drawn in
 * viewport pixels. Four handles show the bounding-box corners.
 */
class vtkHUMeasureRepresentation : public vtkWidgetRepresentation
{
public:
  vtkTypeMacro(vtkHUMeasureRepresentation, vtkWidgetRepresentation);
  static vtkHUMeasureRepresentation* New();
  void PrintSelf(ostream& os, vtkIndent indent) override;

  enum
  {
    Outside = 0,
    NearP1,
    NearP2,
    NearP3,
    NearP4,
    NearROI
  };

  void SetPoint1WorldPosition(const double p[3]);
  void SetPoint2WorldPosition(const double p[3]);
  void GetPoint1WorldPosition(double p[3]) const;
  void GetPoint2WorldPosition(double p[3]) const;

  void SetLabelText(const std::string& text);
  const std::string& GetLabelText() const { return this->LabelText; }

  void SetNormalColor(double r, double g, double b);
  void SetHighlightColor(double r, double g, double b);
  void SetEndpointColor(double r, double g, double b);

  vtkPointHandleRepresentation2D* GetHandle(int index);

  void ApplyColors(bool hot, bool selected);
  void BuildRepresentation() override;
  int ComputeInteractionState(int X, int Y, int modify = 0) override;
  void Highlight(int highlight) override;
  int RenderOverlay(vtkViewport* viewport) override;
  void ReleaseGraphicsResources(vtkWindow* w) override;

protected:
  vtkHUMeasureRepresentation();
  ~vtkHUMeasureRepresentation() override;

  double Point1[3];
  double Point2[3];
  double DisplayCorners[4][3];

  double NormalColor[3];
  double HighlightColor[3];
  double EndpointColor[3];
  bool Hot = false;
  bool Selected = false;

  std::string LabelText;

  vtkSmartPointer<vtkEllipseArcSource> EllipseSource;
  vtkSmartPointer<vtkPolyDataMapper2D> EllipseMapper;
  vtkSmartPointer<vtkActor2D> EllipseActor;
  vtkSmartPointer<vtkTextActor> LabelActor;

  vtkSmartPointer<vtkPointHandleRepresentation2D> Handle1;
  vtkSmartPointer<vtkPointHandleRepresentation2D> Handle2;
  vtkSmartPointer<vtkPointHandleRepresentation2D> Handle3;
  vtkSmartPointer<vtkPointHandleRepresentation2D> Handle4;

private:
  vtkHUMeasureRepresentation(const vtkHUMeasureRepresentation&) = delete;
  void operator=(const vtkHUMeasureRepresentation&) = delete;
};

#endif // vtkHUMeasureRepresentation_h
