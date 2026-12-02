#ifndef vtkAngleMeasureRepresentation_h
#define vtkAngleMeasureRepresentation_h

#include "vtkAngleRepresentation2D.h"
#include "vtkSmartPointer.h"

#include <string>

class vtkTextActor;
class vtkWindow;
class vtkViewport;

/**
 * Representation for one angle measurement.
 *
 * Reuses vtkAngleRepresentation2D's two rays, arc, angle label and three point
 * handles. Adds:
 *  - ray hit testing;
 *  - hover/selection highlighting;
 *  - configurable normal/highlight/endpoint colors.
 *
 * The three world positions are authoritative; camera pan/zoom/flip/rotate
 * only changes their display projection, not the stored world coordinates.
 */
class vtkAngleMeasureRepresentation : public vtkAngleRepresentation2D
{
public:
  vtkTypeMacro(vtkAngleMeasureRepresentation, vtkAngleRepresentation2D);
  static vtkAngleMeasureRepresentation* New();
  void PrintSelf(ostream& os, vtkIndent indent) override;

  /** Compute the angle directly from the three world positions. */
  double GetAngle() override;

  enum
  {
    NearRay1 = 4,
    NearRay2 = 5
  };

  void SetNormalColor(double r, double g, double b);
  void SetHighlightColor(double r, double g, double b);
  void SetEndpointColor(double r, double g, double b);

  /** Set highlight/selection state of rays, arc and handles. */
  void ApplyColors(bool ray1Hot, bool ray2Hot, bool arcHot, bool p1Hot, bool centerHot,
    bool p2Hot, bool selected);

  void BuildRepresentation() override;
  int ComputeInteractionState(int X, int Y, int modify = 0) override;
  void Highlight(int highlight) override;
  int RenderOverlay(vtkViewport* viewport) override;
  void ReleaseGraphicsResources(vtkWindow* w) override;

protected:
  vtkAngleMeasureRepresentation();
  ~vtkAngleMeasureRepresentation() override;

  double NormalColor[3];
  double HighlightColor[3];
  double EndpointColor[3];
  bool Selected = false;
  vtkSmartPointer<vtkTextActor> LabelActor;

private:
  vtkAngleMeasureRepresentation(const vtkAngleMeasureRepresentation&) = delete;
  void operator=(const vtkAngleMeasureRepresentation&) = delete;
};

#endif // vtkAngleMeasureRepresentation_h
