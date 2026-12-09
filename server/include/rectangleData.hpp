#pragma once
//origin, startX, startY, xDepth, yDepth
// Origin is the start index of the rectangle in relation to the pixel data.
// startX and startY are the x and y coordinates of the rectangle.
// xDepth and yDepth represent how far the rectangle extends. 
struct rectangleData{
    int origin;
    int startX;
    int startY;
    int xDepth;
    int yDepth;
};
