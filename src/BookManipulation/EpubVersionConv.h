#pragma once
#ifndef EPUBVERCONV_H
#define EPUBVERCONV_H

#include <QDateTime>
#include <QObject>
#include <QtCore/QList>
#include "BookManipulation/Book.h"

class QString;
class EpubVersionConv
{
public:
	// constructor
	EpubVersionConv(QSharedPointer<Book> book);
	// destructor
	~EpubVersionConv();

	// main work functions
	void convert_to_epub2();
	void convert_to_epub3();
	QString convert_named_entities(QString text);

private:

	struct OpenTagInfo
	{
		TagAtts atts;
		QString tagname;
	};
	struct NavPointInfo {
		int lvl;
		QString navlabel;
		QString bookhref;
	};
	struct PageInfo {
		QString pagenum;
		QString bookhref;
	};

	// common
	QSharedPointer<Book> m_Book;
	void init_members();
	void update_opf_version(const QString &target_version);
	HTMLResource *find_existing_nav_resource();
	QString RegExpSub(const QString &regexp, const QString &alt_pattern, const QString &text, int max_count=0);
	OpenTagInfo parseAttribute(QString tagstring);
	QString opentaginfo_to_string(OpenTagInfo &opentag, QString type = "begin");
	QStringList all_ids;
	QHash<QString, QString> _guide_epubtype_map, _ncx_tagname_map, _namespace_map;
	QHash<QString, QString> named_entities;

	// epub2 to epub3
	void convert_opf_to3();
	void convert_xhtml_to3();
	void build_nav();
	void parse_ncx(QString text);
	QString format_nav_text(QString text);

	QList<NavPointInfo> toclist;
	QList<PageInfo> pagelist;
	QString doctitle = "";
	QString valid_id(QString candidate);
	QList<GuideEntry> guide_res;

	// epub3 to epub2
	void convert_opf_to2();
	void convert_xhtml_to2();
	void build_toc();
};
#endif //EPUBVERCONV_H