# biotool1

"biotool1" a Cellular Biology tool writen in C++x17, using Qt6 and OpenGL.

## Install
You can build biotool1 with CMake:

* `cmake -S . -B build`
* `cmake --build build`

Then you sould find a "biotool1" executable in this folder.

## Windows Installer (NSIS)
The CMake setup bundles Qt6 dependencies using `windeployqt` and packages an NSIS installer via CPack.

1. Configure and build:
   - `cmake -S . -B build`
   - `cmake --build build --config Release`
2. Create the installer (from the build directory):
   - `cpack -G NSIS`

The resulting installer includes Qt6 plugins and DLLs needed to run the app.

## Automatic analysis

The button "Automatic analysis" finds the cells of the whole image. It makes the same two outlines per cell as the manual mode. The outer outline is the cell. The inner outline is the patch of basal bodies.

The image must be an RGB image. Red must show the patches. Green must show the cell borders. If your microscope gives one channel per page of a TIFF file, merge the channels first. For example, with ImageMagick:

`magick "in.tif[0]" "in.tif[1]" -size 1024x1024 xc:black -combine merged.png`

The tool ignores each cell that touches the edge of the image. It also ignores a cell that has more than one patch. Make sure that you check the result by eye, and fix a wrong cell with the edit mode.

The dialog has the parameters. The tool saves them. Sizes are for an image of 512 pixels, and they scale with the real image.

OpenCV does the image work. CMake downloads it with CPM and builds it as a static library.
