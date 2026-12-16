#ifndef ODS_BOOK_IO_H
#define ODS_BOOK_IO_H

#include "AscdIO.h"
#include <DataIO.h>
#include <vector>

bool IsODSBookFile(BPositionIO* source);
status_t SaveODSBook(const std::vector<AscdSheet>& sheets, BPositionIO* dest);
status_t LoadODSBook(BPositionIO* source, std::vector<AscdSheet>* outSheets);

#endif
