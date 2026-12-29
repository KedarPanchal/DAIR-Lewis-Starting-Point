import shapely
import sys

from shapely.errors import GEOSException
from shapely.validation import explain_validity

# Validate the first line: shape
shape_line = next(sys.stdin, None)
if not shape_line:
    print("Error: No input provided for shape.", file=sys.stderr)
    sys.exit(1)
shape_line = shape_line.strip()

try:
    geometry = shapely.from_wkt(shape_line)
except GEOSException:
    print("Error: Invalid WKT format for shape.", file=sys.stderr)
    sys.exit(1)

if not geometry.is_valid:
    print(f"Error: The provided shape is not valid because {explain_validity(geometry)}", file=sys.stderr)
    sys.exit(1)

# Validate the second line: layers
layers_line = next(sys.stdin, None)
if not layers_line:
    print("Error: No input provided for layers.", file=sys.stderr)
    sys.exit(1)

layer_parameters = layers_line.strip().split()
try:
    layer_count = int(layer_parameters[0])
except ValueError:
    print("Error: The first parameter for layers must be an integer.", file=sys.stderr)
    sys.exit(1)

if layer_count <= 0:
    print("Error: The number of layers must be a positive integer.", file=sys.stderr)
    sys.exit(1)
if layer_count > len(layer_parameters) - 1:
    print(f"Error: Expected {layer_count} layers, but only {len(layer_parameters) - 1} provided.", file=sys.stderr)
    sys.exit(1)

layers = iter(layer_parameters[1:])
for i in range(layer_count):
    try:
        l = float(next(layers))
        o_max = float(next(layers))
    except StopIteration:
        print(f"Error: Not enough parameters provided for layer {i + 1}.", file=sys.stderr)
        sys.exit(1)
    except ValueError:
        print(f"Error: Layer parameters must be numeric values.", file=sys.stderr)
        sys.exit(1)

# Validate the third line: robot parameters
robot_line = next(sys.stdin, None)
if not robot_line:
    print("Error: No input provided for robot parameters.", file=sys.stderr)
    sys.exit(1)

robot_parameters = robot_line.strip().split()
if len(robot_parameters) != 2:
    print("Error: Robot parameters must contain exactly two values.", file=sys.stderr)
    sys.exit(1)

try:
    theta_max = float(robot_parameters[0])
    r = float(robot_parameters[1])
except ValueError:
    print("Error: Robot parameters must be numeric values.", file=sys.stderr)
    sys.exit(1)
