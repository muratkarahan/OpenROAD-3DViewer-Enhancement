// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2025, The OpenROAD Authors

#include "chiplet3DWidget.h"

#include <GL/gl.h>

#include <QMouseEvent>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "odb/db.h"
#include "odb/dbShape.h"
#include "odb/dbTransform.h"
#include "odb/geom.h"
#include "odb/unfoldedModel.h"
#include "utl/Logger.h"

namespace {
constexpr float INITIAL_DISTANCE_FACTOR = 2.0f;
constexpr float LAYER_GAP_FACTOR = 2.0f;
constexpr float MIN_DISTANCE_CHECK = 1.0f;
constexpr float DEFAULT_DISTANCE = 1000.0f;
constexpr float DEFAULT_SAFE_SIZE = 1000.0f;
constexpr float NEAR_FAR_FACTOR = 2.0f;
constexpr float MIN_Z_NEAR = 0.1f;
constexpr float MAX_Z_FAR_OFFSET = 10000.0f;
constexpr float GRID_SIZE_FACTOR = 1.5f;
constexpr float GRID_STEPS = 5.0f;
constexpr float GRID_Z_OFFSET_FACTOR = 0.05f;
constexpr int GRID_LINE_COUNT = 5;
constexpr float ROTATION_SENSITIVITY = 2.0f;
constexpr float PAN_SENSITIVITY = 0.002f;
constexpr float ZOOM_IN_FACTOR = 0.75f;
constexpr float ZOOM_OUT_FACTOR = 1.33f;
constexpr float Z_SCALE = 30.0f;  // Exaggerate Z for visibility

static const std::array<QVector3D, 7> COLOR_PALETTE = {{{0.0f, 1.0f, 0.0f},
                                                        {1.0f, 1.0f, 0.0f},
                                                        {0.0f, 1.0f, 1.0f},
                                                        {1.0f, 0.0f, 1.0f},
                                                        {1.0f, 0.5f, 0.0f},
                                                        {0.5f, 0.5f, 1.0f},
                                                        {1.0f, 0.0f, 0.0f}}};

// Metal layer colors matching OpenROAD convention
static const std::array<QVector3D, 10> METAL_COLORS = {{
    {0.27f, 0.53f, 1.0f},   // metal1 - blue
    {1.0f, 0.27f, 0.27f},   // metal2 - red
    {0.27f, 0.87f, 0.27f},  // metal3 - green
    {1.0f, 0.84f, 0.0f},    // metal4 - gold
    {1.0f, 0.47f, 0.20f},   // metal5 - orange
    {0.80f, 0.40f, 1.0f},   // metal6 - purple
    {0.0f, 1.0f, 1.0f},     // metal7 - cyan
    {1.0f, 0.75f, 0.80f},   // metal8 - pink
    {0.75f, 0.75f, 0.75f},  // metal9 - silver
    {1.0f, 1.0f, 1.0f},     // metal10 - white
}};

}  // namespace

namespace gui {

Chiplet3DWidget::Chiplet3DWidget(QWidget* parent) : QOpenGLWidget(parent)
{
}

void Chiplet3DWidget::setChip(odb::dbChip* chip)
{
  chip_ = chip;
  buildGeometries();
  update();
}

void Chiplet3DWidget::setLogger(utl::Logger* logger)
{
  logger_ = logger;
}

void Chiplet3DWidget::initializeGL()
{
  glClearColor(0.05f, 0.05f, 0.08f, 1.0f);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glDisable(GL_LIGHTING);
  glDisable(GL_TEXTURE_2D);
  glLineWidth(2.0f);
}

void Chiplet3DWidget::addBox(const QVector3D& lo,
                             const QVector3D& hi,
                             const QVector3D& color)
{
  int base = vertices_.size();
  // 8 corners of a box
  vertices_.push_back({QVector3D(lo.x(), lo.y(), lo.z()), color});  // 0
  vertices_.push_back({QVector3D(hi.x(), lo.y(), lo.z()), color});  // 1
  vertices_.push_back({QVector3D(hi.x(), hi.y(), lo.z()), color});  // 2
  vertices_.push_back({QVector3D(lo.x(), hi.y(), lo.z()), color});  // 3
  vertices_.push_back({QVector3D(lo.x(), lo.y(), hi.z()), color});  // 4
  vertices_.push_back({QVector3D(hi.x(), lo.y(), hi.z()), color});  // 5
  vertices_.push_back({QVector3D(hi.x(), hi.y(), hi.z()), color});  // 6
  vertices_.push_back({QVector3D(lo.x(), hi.y(), hi.z()), color});  // 7

  // Bottom face
  indices_lines_.push_back(base + 0); indices_lines_.push_back(base + 1);
  indices_lines_.push_back(base + 1); indices_lines_.push_back(base + 2);
  indices_lines_.push_back(base + 2); indices_lines_.push_back(base + 3);
  indices_lines_.push_back(base + 3); indices_lines_.push_back(base + 0);
  // Top face
  indices_lines_.push_back(base + 4); indices_lines_.push_back(base + 5);
  indices_lines_.push_back(base + 5); indices_lines_.push_back(base + 6);
  indices_lines_.push_back(base + 6); indices_lines_.push_back(base + 7);
  indices_lines_.push_back(base + 7); indices_lines_.push_back(base + 4);
  // Vertical edges
  indices_lines_.push_back(base + 0); indices_lines_.push_back(base + 4);
  indices_lines_.push_back(base + 1); indices_lines_.push_back(base + 5);
  indices_lines_.push_back(base + 2); indices_lines_.push_back(base + 6);
  indices_lines_.push_back(base + 3); indices_lines_.push_back(base + 7);
}

void Chiplet3DWidget::buildGeometries()
{
  if (!chip_) {
    return;
  }

  vertices_.clear();
  indices_lines_.clear();
  quads_.clear();
  route_segments_.clear();
  is_single_die_ = false;

  // Try chiplet mode first
  odb::UnfoldedModel model(logger_, chip_);
  if (!model.getChips().empty()) {
    buildChipletGeometries();
    return;
  }

  // Fallback: single-die metal layer stack
  buildSingleDieGeometries();
}

void Chiplet3DWidget::buildChipletGeometries()
{
  odb::Cuboid global_cuboid = chip_->getCuboid();
  odb::UnfoldedModel model(logger_, chip_);
  odb::dbTransform center_transform
      = odb::dbTransform(odb::Point3D(-global_cuboid.xCenter(),
                                      -global_cuboid.yCenter(),
                                      -global_cuboid.zCenter()));

  float cx = (global_cuboid.xMin() + global_cuboid.xMax()) / 2.0f;
  float cy = (global_cuboid.yMin() + global_cuboid.yMax()) / 2.0f;
  center_ = QVector3D(cx, cy, 0.0f);

  float dx = global_cuboid.dx();
  float dy = global_cuboid.dy();
  float dz = global_cuboid.dz() * LAYER_GAP_FACTOR;
  bounding_radius_ = std::sqrt(dx * dx + dy * dy + dz * dz) / 2.0f;

  distance_ = bounding_radius_ * INITIAL_DISTANCE_FACTOR;
  if (distance_ < MIN_DISTANCE_CHECK) {
    distance_ = DEFAULT_DISTANCE;
  }

  int index = 0;
  for (const auto& chip : model.getChips()) {
    odb::Cuboid draw_cuboid = chip.cuboid;
    center_transform.apply(draw_cuboid);
    QVector3D color = COLOR_PALETTE[index++ % COLOR_PALETTE.size()];

    int base = vertices_.size();
    for (const auto& p : draw_cuboid.getPoints()) {
      vertices_.push_back({QVector3D(p.x(), p.y(), p.z()), color});
    }

    indices_lines_.push_back(base + 0); indices_lines_.push_back(base + 1);
    indices_lines_.push_back(base + 1); indices_lines_.push_back(base + 2);
    indices_lines_.push_back(base + 2); indices_lines_.push_back(base + 3);
    indices_lines_.push_back(base + 3); indices_lines_.push_back(base + 0);

    indices_lines_.push_back(base + 4); indices_lines_.push_back(base + 5);
    indices_lines_.push_back(base + 5); indices_lines_.push_back(base + 6);
    indices_lines_.push_back(base + 6); indices_lines_.push_back(base + 7);
    indices_lines_.push_back(base + 7); indices_lines_.push_back(base + 4);

    indices_lines_.push_back(base + 0); indices_lines_.push_back(base + 4);
    indices_lines_.push_back(base + 1); indices_lines_.push_back(base + 5);
    indices_lines_.push_back(base + 2); indices_lines_.push_back(base + 6);
    indices_lines_.push_back(base + 3); indices_lines_.push_back(base + 7);
  }
}

void Chiplet3DWidget::buildSingleDieGeometries()
{
  is_single_die_ = true;

  odb::dbBlock* block = chip_->getBlock();
  if (!block) {
    return;
  }

  odb::dbTech* tech = chip_->getTech();
  if (!tech) {
    return;
  }

  
  odb::Rect die_area = block->getDieArea();
  // Convert from DBU to microns for manageable 3D coordinates
  int dbu_per_micron = block->getDbUnitsPerMicron();
  float dbu_scale = (dbu_per_micron > 0) ? (1.0f / dbu_per_micron) : 1.0f;

  float die_xmin = die_area.xMin() * dbu_scale;
  float die_ymin = die_area.yMin() * dbu_scale;
  float die_xmax = die_area.xMax() * dbu_scale;
  float die_ymax = die_area.yMax() * dbu_scale;

  float cx = (die_xmin + die_xmax) / 2.0f;
  float cy = (die_ymin + die_ymax) / 2.0f;

  float dx = die_xmax - die_xmin;
  float dy = die_ymax - die_ymin;

  // Collect routing layers with thickness
  struct LayerInfo {
    odb::dbTechLayer* layer;
    float z_bottom;
    float thickness;
    int routing_level;
    QVector3D color;
  };

  std::vector<LayerInfo> routing_layers;
  float cumulative_z = 0.0f;

  for (odb::dbTechLayer* layer : tech->getLayers()) {
    if (layer->getType() != odb::dbTechLayerType::ROUTING) {
      continue;
    }

    uint32_t thk = 0;
    float thickness;
    if (layer->getThickness(thk) && thk > 0) {
      thickness = static_cast<float>(thk) * dbu_scale;
    } else {
      // Default thickness if not specified in LEF
      thickness = dx * 0.003f;
    }

    int rl = layer->getRoutingLevel();
    int color_idx = (rl - 1) % METAL_COLORS.size();

    LayerInfo info;
    info.layer = layer;
    info.z_bottom = cumulative_z;
    info.thickness = thickness * Z_SCALE;
    info.routing_level = rl;
    info.color = METAL_COLORS[color_idx];
    routing_layers.push_back(info);

    // Gap between layers (same as thickness for visual separation)
    cumulative_z += thickness * Z_SCALE + thickness * Z_SCALE * 0.8f;
  }

  if (routing_layers.empty()) {
    return;
  }

  float total_z = cumulative_z;

  center_ = QVector3D(cx, cy, total_z / 2.0f);
  bounding_radius_ = std::sqrt(dx * dx + dy * dy + total_z * total_z) / 2.0f;
  distance_ = bounding_radius_ * INITIAL_DISTANCE_FACTOR;
  if (distance_ < MIN_DISTANCE_CHECK) {
    distance_ = DEFAULT_DISTANCE;
  }

  // Set isometric camera angle for optimal initial view
  rotation_ = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, -35.0f)
            * QQuaternion::fromAxisAndAngle(0.0f, 0.0f, 1.0f, 45.0f);

  // 1. Substrate (silicon die) as a thin box
  float sub_thickness = routing_layers[0].thickness * 0.5f;
  QVector3D sub_color(0.15f, 0.15f, 0.25f);
  addBox(QVector3D(die_xmin - cx, die_ymin - cy, -sub_thickness - center_.z()),
         QVector3D(die_xmax - cx, die_ymax - cy, 0.0f - center_.z()),
         sub_color);

  // Also draw substrate as semi-transparent quad
  quads_.push_back({
      QVector3D(die_xmin - cx, die_ymin - cy, -0.5f * sub_thickness - center_.z()),
      QVector3D(die_xmax - cx, die_ymin - cy, -0.5f * sub_thickness - center_.z()),
      QVector3D(die_xmax - cx, die_ymax - cy, -0.5f * sub_thickness - center_.z()),
      QVector3D(die_xmin - cx, die_ymax - cy, -0.5f * sub_thickness - center_.z()),
      QVector3D(0.1f, 0.1f, 0.2f),
      0.3f
  });

  // 2. Semi-transparent metal layer planes + wireframe outlines
  for (const auto& li : routing_layers) {
    float z_bot = li.z_bottom - center_.z();
    float z_top = li.z_bottom + li.thickness - center_.z();

    // Semi-transparent plane for this layer
    quads_.push_back({
        QVector3D(die_xmin - cx, die_ymin - cy, (z_bot + z_top) / 2.0f),
        QVector3D(die_xmax - cx, die_ymin - cy, (z_bot + z_top) / 2.0f),
        QVector3D(die_xmax - cx, die_ymax - cy, (z_bot + z_top) / 2.0f),
        QVector3D(die_xmin - cx, die_ymax - cy, (z_bot + z_top) / 2.0f),
        li.color,
        0.12f
    });

    // Wireframe box outline for this layer
    addBox(QVector3D(die_xmin - cx, die_ymin - cy, z_bot),
           QVector3D(die_xmax - cx, die_ymax - cy, z_top),
           li.color * 0.5f);
  }

  // 3. Route wire shapes for each net
  int max_segs_per_layer = 2000;  // Increased for better detail
  std::vector<int> seg_count(routing_layers.size(), 0);

  for (odb::dbNet* net : block->getNets()) {
    odb::dbWire* wire = net->getWire();
    if (!wire) {
      continue;
    }

    odb::dbWireShapeItr itr;
    odb::dbShape shape;
    itr.begin(wire);

    while (itr.next(shape)) {
      if (shape.isVia()) {
        continue;
      }
      odb::dbTechLayer* layer = shape.getTechLayer();
      if (!layer || layer->getType() != odb::dbTechLayerType::ROUTING) {
        continue;
      }

      // Find the layer info
      int rl = layer->getRoutingLevel();
      int idx = -1;
      for (size_t i = 0; i < routing_layers.size(); i++) {
        if (routing_layers[i].routing_level == rl) {
          idx = i;
          break;
        }
      }
      if (idx < 0 || seg_count[idx] >= max_segs_per_layer) {
        continue;
      }
      seg_count[idx]++;

      odb::Rect rect = shape.getBox();
      float z_mid = routing_layers[idx].z_bottom
                    + routing_layers[idx].thickness / 2.0f
                    - center_.z();

      // Draw the wire segment as a line at the layer's Z height
      float x1 = rect.xMin() * dbu_scale - cx;
      float y1 = rect.yMin() * dbu_scale - cy;
      float x2 = rect.xMax() * dbu_scale - cx;
      float y2 = rect.yMax() * dbu_scale - cy;

      // Determine if horizontal or vertical wire
      if (std::abs(x2 - x1) > std::abs(y2 - y1)) {
        // Horizontal wire
        float ymid = (y1 + y2) / 2.0f;
        route_segments_.push_back({
            QVector3D(x1, ymid, z_mid),
            QVector3D(x2, ymid, z_mid),
            routing_layers[idx].color
        });
      } else {
        // Vertical wire
        float xmid = (x1 + x2) / 2.0f;
        route_segments_.push_back({
            QVector3D(xmid, y1, z_mid),
            QVector3D(xmid, y2, z_mid),
            routing_layers[idx].color
        });
      }
    }
  }

  // 4. Via connections (vertical lines between layers)
  for (odb::dbNet* net : block->getNets()) {
    odb::dbWire* wire = net->getWire();
    if (!wire) {
      continue;
    }

    odb::dbWireShapeItr itr;
    odb::dbShape shape;
    itr.begin(wire);

    while (itr.next(shape)) {
      if (!shape.isVia()) {
        continue;
      }
      odb::Rect box = shape.getBox();
      float vx = (box.xMin() + box.xMax()) / 2.0f * dbu_scale - cx;
      float vy = (box.yMin() + box.yMax()) / 2.0f * dbu_scale - cy;

      // Find the two layers this via connects
      odb::dbTechVia* tech_via = shape.getTechVia();
      if (!tech_via) {
        continue;
      }

      odb::dbTechLayer* bot_layer = tech_via->getBottomLayer();
      odb::dbTechLayer* top_layer = tech_via->getTopLayer();
      if (!bot_layer || !top_layer) {
        continue;
      }

      float z_bot = -center_.z();
      float z_top = -center_.z();
      for (const auto& li : routing_layers) {
        if (li.routing_level == bot_layer->getRoutingLevel()) {
          z_bot = li.z_bottom + li.thickness / 2.0f - center_.z();
        }
        if (li.routing_level == top_layer->getRoutingLevel()) {
          z_top = li.z_bottom + li.thickness / 2.0f - center_.z();
        }
      }

      route_segments_.push_back({
          QVector3D(vx, vy, z_bot),
          QVector3D(vx, vy, z_top),
          QVector3D(1.0f, 1.0f, 1.0f)  // white vias
      });
    }
  }
}

void Chiplet3DWidget::paintGL()
{
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  glMatrixMode(GL_PROJECTION);
  QMatrix4x4 proj;

  float safe_size = bounding_radius_;
  if (safe_size < 1.0f) {
    safe_size = DEFAULT_SAFE_SIZE;
  }

  float zNear = distance_ - safe_size * NEAR_FAR_FACTOR;
  float zFar = distance_ + safe_size * NEAR_FAR_FACTOR;

  zNear = std::max(zNear, MIN_Z_NEAR);
  if (zFar < zNear + MIN_DISTANCE_CHECK) {
    zFar = zNear + MAX_Z_FAR_OFFSET;
  }

  qreal aspect = qreal(width()) / qreal(height() ? height() : 1);
  proj.perspective(45.0f, aspect, zNear, zFar);
  glLoadMatrixf(proj.constData());

  glMatrixMode(GL_MODELVIEW);
  QMatrix4x4 matrix;
  matrix.translate(pan_x_, pan_y_, -distance_);
  matrix.rotate(rotation_);
  glLoadMatrixf(matrix.constData());

  // Draw Reference Grid
  glBegin(GL_LINES);
  glColor3f(0.3f, 0.3f, 0.3f);
  float grid_size = safe_size * GRID_SIZE_FACTOR;
  float step = grid_size / GRID_STEPS;
  float grid_z = -center_.z() - (distance_ * GRID_Z_OFFSET_FACTOR * 0.5f);

  for (int i = -GRID_LINE_COUNT; i <= GRID_LINE_COUNT; ++i) {
    float pos = i * step;
    glVertex3f(pos, -grid_size, grid_z);
    glVertex3f(pos, grid_size, grid_z);
    glVertex3f(-grid_size, pos, grid_z);
    glVertex3f(grid_size, pos, grid_z);
  }
  glEnd();

  // Draw semi-transparent quads (layer planes)
  if (!quads_.empty()) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);

    for (const auto& q : quads_) {
      glBegin(GL_QUADS);
      glColor4f(q.color.x(), q.color.y(), q.color.z(), q.alpha);
      glVertex3f(q.p0.x(), q.p0.y(), q.p0.z());
      glVertex3f(q.p1.x(), q.p1.y(), q.p1.z());
      glVertex3f(q.p2.x(), q.p2.y(), q.p2.z());
      glVertex3f(q.p3.x(), q.p3.y(), q.p3.z());
      glEnd();
    }

    glDepthMask(GL_TRUE);
  }

  // Draw route segments (single-die mode)
  if (!route_segments_.empty()) {
    glLineWidth(2.5f);
    glBegin(GL_LINES);
    for (const auto& seg : route_segments_) {
      glColor4f(seg.color.x(), seg.color.y(), seg.color.z(), 0.9f);
      glVertex3f(seg.from.x(), seg.from.y(), seg.from.z());
      glVertex3f(seg.to.x(), seg.to.y(), seg.to.z());
    }
    glEnd();
    glLineWidth(2.0f);
  }

  if (vertices_.empty()) {
    return;
  }

  // Draw wireframe edges
  glBegin(GL_LINES);
  for (uint16_t idx : indices_lines_) {
    if (idx < vertices_.size()) {
      const auto& v = vertices_[idx];
      glColor3f(v.color.x(), v.color.y(), v.color.z());
      glVertex3f(v.position.x(), v.position.y(), v.position.z());
    }
  }
  glEnd();
}

void Chiplet3DWidget::mousePressEvent(QMouseEvent* e)
{
  mouse_press_position_ = QVector2D(e->localPos());
}

void Chiplet3DWidget::mouseReleaseEvent(QMouseEvent* e)
{
}

void Chiplet3DWidget::mouseMoveEvent(QMouseEvent* e)
{
  QVector2D diff = QVector2D(e->localPos()) - mouse_press_position_;
  mouse_press_position_ = QVector2D(e->localPos());

  if (e->buttons() & Qt::LeftButton) {
    QVector3D n = QVector3D(diff.y(), diff.x(), 0.0).normalized();
    float angle = diff.length() / ROTATION_SENSITIVITY;
    rotation_ = QQuaternion::fromAxisAndAngle(n, angle) * rotation_;
  } else if (e->buttons() & Qt::RightButton) {
    float scale = distance_ * PAN_SENSITIVITY;
    pan_x_ += diff.x() * scale;
    pan_y_ -= diff.y() * scale;
  }
  update();
}

void Chiplet3DWidget::wheelEvent(QWheelEvent* e)
{
  if (e->angleDelta().y() > 0) {
    distance_ *= ZOOM_IN_FACTOR;
    if (distance_ < 1.0f) {
      distance_ = 1.0f;
    }
  } else {
    distance_ *= ZOOM_OUT_FACTOR;
  }
  update();
}

void Chiplet3DWidget::setIsometricView()
{
  rotation_ = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, -35.0f)
            * QQuaternion::fromAxisAndAngle(0.0f, 0.0f, 1.0f, 45.0f);
  pan_x_ = 0.0f;
  pan_y_ = 0.0f;
  update();
}

void Chiplet3DWidget::setTopView()
{
  rotation_ = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, -90.0f);
  pan_x_ = 0.0f;
  pan_y_ = 0.0f;
  update();
}

void Chiplet3DWidget::setFrontView()
{
  rotation_ = QQuaternion();
  pan_x_ = 0.0f;
  pan_y_ = 0.0f;
  update();
}

void Chiplet3DWidget::setSideView()
{
  rotation_ = QQuaternion::fromAxisAndAngle(0.0f, 1.0f, 0.0f, 90.0f);
  pan_x_ = 0.0f;
  pan_y_ = 0.0f;
  update();
}

void Chiplet3DWidget::setZoomDistance(float dist)
{
  distance_ = dist;
  if (distance_ < 1.0f) distance_ = 1.0f;
  update();
}

void Chiplet3DWidget::resetView()
{
  setIsometricView();
  distance_ = bounding_radius_ * INITIAL_DISTANCE_FACTOR;
  update();
}


void Chiplet3DWidget::keyPressEvent(QKeyEvent* e)
{
  switch (e->key()) {
    case Qt::Key_R:  // Reset to isometric view
      rotation_ = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, -35.0f)
                * QQuaternion::fromAxisAndAngle(0.0f, 0.0f, 1.0f, 45.0f);
      pan_x_ = 0.0f;
      pan_y_ = 0.0f;
      distance_ = bounding_radius_ * INITIAL_DISTANCE_FACTOR;
      break;
    case Qt::Key_T:  // Top-down view
      rotation_ = QQuaternion::fromAxisAndAngle(1.0f, 0.0f, 0.0f, -90.0f);
      pan_x_ = 0.0f;
      pan_y_ = 0.0f;
      break;
    case Qt::Key_F:  // Front view
      rotation_ = QQuaternion();
      pan_x_ = 0.0f;
      pan_y_ = 0.0f;
      break;
    case Qt::Key_Plus:
    case Qt::Key_Equal:
      distance_ *= ZOOM_IN_FACTOR;
      if (distance_ < 1.0f) distance_ = 1.0f;
      break;
    case Qt::Key_Minus:
      distance_ *= ZOOM_OUT_FACTOR;
      break;
    default:
      QOpenGLWidget::keyPressEvent(e);
      return;
  }
  update();
}

}  // namespace gui
