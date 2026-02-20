// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2025, The OpenROAD Authors

#pragma once

#include <QKeyEvent>
#include <QMatrix4x4>
#include <QOpenGLWidget>
#include <QQuaternion>
#include <QVector2D>
#include <QVector3D>
#include <cstdint>
#include <vector>

namespace odb {
class dbChip;
class dbBlock;
class dbTech;
}  // namespace odb

namespace utl {
class Logger;
}

namespace gui {

class Chiplet3DWidget : public QOpenGLWidget
{
  Q_OBJECT

 public:
  explicit Chiplet3DWidget(QWidget* parent = nullptr);
  ~Chiplet3DWidget() override = default;

  void setChip(odb::dbChip* chip);
  void setLogger(utl::Logger* logger);

  // Camera control API for TCL
  void setIsometricView();
  void setTopView();
  void setFrontView();
  void setSideView();
  void setZoomDistance(float dist);
  float getZoomDistance() const { return distance_; }
  void resetView();


 protected:
  void initializeGL() override;
  void paintGL() override;

  void mousePressEvent(QMouseEvent* e) override;
  void mouseReleaseEvent(QMouseEvent* e) override;
  void mouseMoveEvent(QMouseEvent* e) override;
  void wheelEvent(QWheelEvent* e) override;
  void keyPressEvent(QKeyEvent* e) override;

 private:
  void buildGeometries();
  void buildChipletGeometries();
  void buildSingleDieGeometries();

  void addBox(const QVector3D& lo,
              const QVector3D& hi,
              const QVector3D& color);

  odb::dbChip* chip_ = nullptr;
  utl::Logger* logger_ = nullptr;

  QVector2D mouse_press_position_;
  QQuaternion rotation_;

  float distance_ = 10.0f;
  float pan_x_ = 0.0f;
  float pan_y_ = 0.0f;

  float bounding_radius_ = 10.0f;
  QVector3D center_ = QVector3D(0, 0, 0);

  bool is_single_die_ = false;

  struct VertexData
  {
    QVector3D position;
    QVector3D color;
  };

  struct QuadData
  {
    QVector3D p0, p1, p2, p3;
    QVector3D color;
    float alpha;
  };

  std::vector<VertexData> vertices_;
  std::vector<uint16_t> indices_lines_;
  std::vector<QuadData> quads_;

  struct RouteSegment
  {
    QVector3D from;
    QVector3D to;
    QVector3D color;
  };
  std::vector<RouteSegment> route_segments_;
};

}  // namespace gui
