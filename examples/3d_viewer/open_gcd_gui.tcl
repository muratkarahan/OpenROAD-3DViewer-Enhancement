read_lef /home/test/github/OpenROAD-flow-scripts/flow/platforms/nangate45/lef/NangateOpenCellLibrary.tech.lef
read_lef /home/test/github/OpenROAD-flow-scripts/flow/platforms/nangate45/lef/NangateOpenCellLibrary.macro.mod.lef
read_liberty /home/test/github/OpenROAD-flow-scripts/flow/platforms/nangate45/lib/NangateOpenCellLibrary_typical.lib
read_def /home/test/github/OpenROAD/test/gcd_nangate45.def
source /home/test/github/OpenROAD-flow-scripts/flow/designs/nangate45/gcd/constraint.sdc

report_checks -path_delay max -format full_clock_expanded
report_checks -path_delay min -format full_clock_expanded
report_tns
report_wns

gui::show_widget "3D Viewer"
gui::fit

# 3D View camera control
gui::set_3d_view "iso"
gui::set_3d_zoom 80.0
