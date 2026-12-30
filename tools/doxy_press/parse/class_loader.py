from __future__ import annotations
from ..model import Inventory, ClassDoc, VarGroupDoc
from ..parse.parse_pieces import (
    parse_description,
    parse_enum,
    parse_function,
    parse_typedef,
    parse_variable,
)
from ..resolver import Resolver
from .xml_utilities import element_text, bool_attr, read_class_xml, read_pieces
from pathlib import Path

import xml.etree.ElementTree as ET

def _is_default_or_deleted_or_undocumented(el: ET.Element, resolver: Resolver):
    definition = el.findtext("definition", "") or ""
    if "=default" in definition or "=delete" in definition: return True
    argsstring = el.findtext("argsstring", "") or ""
    if "=default" in argsstring or "=delete" in argsstring: return True
    if _is_constructor(el):
        [brief, details] = parse_description(el, resolver)
        if brief == "" and details == "": return True
    return False

def _is_destructor(el: ET.Element):
    return element_text(el.find("name")).startswith("~")

def _is_constructor(el: ET.Element):
    parts = element_text(el.find("qualifiedname")).split("::")
    return len(parts) > 1 and parts[-1] == parts[-2]

def _is_factory(el: ET.Element):
    return bool_attr(el, "static") and element_text(el.find("name")).startswith("Create")

def _read_section_description(el: ET.Element, resolver: Resolver):
    if el is None: return ""
    return " ".join(read_pieces(para, resolver) for para in el.findall("para"))

def load_class(inventory: Inventory, id: str, xml_dir: Path, resolver: Resolver, sort_variables = False):
    el = read_class_xml(xml_dir, id)

    # multiple inheritance unsupported
    base_class_id = None
    for base in el.findall("basecompoundref"):
        base_class_id = base.get("refid")
        if base_class_id: break

    [brief, details] = parse_description(el, resolver)

    class_doc = ClassDoc(
        id = id,
        name = inventory.classes[id].name,
        display = inventory.classes[id].display,
        base_class_id = base_class_id,
        brief = brief,
        details = details
    )

    for inner_class in el.findall("innerclass"):
        inner_class_id = inner_class.get("refid")
        if inner_class_id:
            class_doc.inner_classes.append(
                load_class(
                    inventory,
                    inner_class_id,
                    xml_dir,
                    resolver,
                    True
                )
            )

    for section in el.findall("sectiondef"):
        var_group = None
        if section.get("kind") == "user-defined":
            var_group = VarGroupDoc(
                header = element_text(section.find("header")),
                description = _read_section_description(section.find("description"), resolver)
            )

        for member in section.findall("memberdef"):
            # skip non-public members
            if member.get("prot") != "public":
                continue

            kind = member.get("kind")
            if kind == "variable":
                if var_group is not None:
                    var_group.variables.append(parse_variable(member, resolver))
                else:
                    class_doc.variables.append(parse_variable(member, resolver))
            if kind == "enum":
                class_doc.enums.append(parse_enum(member, resolver))
            if kind == "typedef":
                class_doc.typedefs.append(parse_typedef(member, resolver))
            if kind == "function":
                if _is_default_or_deleted_or_undocumented(member, resolver) or _is_destructor(member):
                    continue
                if _is_constructor(member):
                    class_doc.constructors.append(parse_function(member, resolver))
                elif _is_factory(member):
                    class_doc.factories.append(parse_function(member, resolver))
                else:
                    class_doc.functions.append(parse_function(member, resolver))

        if var_group is not None and var_group.variables:
            class_doc.var_groups.append(var_group)

    if sort_variables:
        class_doc.variables.sort(key=lambda v: v.line)

    return class_doc
