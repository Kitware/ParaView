// SPDX-FileCopyrightText: Copyright (c) Kitware Inc.
// SPDX-License-Identifier: BSD-3-Clause
#ifndef pqNewPresetDialog_h
#define pqNewPresetDialog_h

#include "pqComponentsModule.h"
#include "pqDialog.h"

#include <QScopedPointer>

/**
 * @brief pqNewPresetDialog is a dialog window that is used to create a new
 * settings preset.
 */
class PQCOMPONENTS_EXPORT pqNewPresetDialog : public pqDialog
{
  Q_OBJECT
  typedef pqDialog Superclass;

public:
  pqNewPresetDialog(QWidget* parent = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
  ~pqNewPresetDialog() override;

  /**
   * Return the name of the preset
   */
  const QString& name() { return this->Name; }

  /**
   * Set used preset names for input validation
   */
  void setUsedNames(const std::vector<std::string>& names);

public Q_SLOTS: // NOLINT(readability-redundant-access-specifiers)
  /**
   * Store the name of the preset after accept.
   * This slot is connected in pqPropertiesPanel to add a new preset
   */
  void accept() override;

private:
  Q_DISABLE_COPY(pqNewPresetDialog)
  class pqInternals;
  QScopedPointer<pqInternals> Internals;
  friend class pqInternals;

  QString Name;
  std::vector<std::string> usedNames;
};

#endif
