#ifndef THRUSTER_H
#define THRUSTER_H

#include "Std_Types.h"

Std_ReturnType Thruster_ParseSpeed(const uint8 *data,
                                   uint8 length,
                                   sint32 *speed_rpm);



void Thruster_Process(void);


#endif



