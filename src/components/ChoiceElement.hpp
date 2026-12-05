#pragma once

// What the controls that pick one of their <tm-option> children share: dropdown, segmented, tabs, nav rail, bottom
// nav, stepper. Internal

#include "KitElement.hpp"
#include "tmui/components/Selection.hpp"

#include <optional>
#include <string>
#include <vector>

namespace tmui::detail {

std::optional<ToneName> toneFromString(const std::string& tone);

/** The <tm-option> children of [element], in order */
std::vector<Option> readOptions(const Rml::Element* element);

/** Adds a <tm-option> for [option] at the end of [parent] */
void addOption(Rml::Element* parent, const Option& option);

/** Sets value= and sends a change event with a value parameter, as a user's pick */
void pick(Rml::Element* element, const std::string& value);

/** A control whose options are its <tm-option> children: builds again when they change */
class ChoiceElement : public KitElement {
public:
    using KitElement::KitElement;

protected:
    void OnChildAdd(Rml::Element* child) override;
    void OnChildRemove(Rml::Element* child) override;
};

} // namespace tmui::detail
