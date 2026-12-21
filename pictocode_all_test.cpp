// Tests all classes and dialogs, used to measure the code coverage
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QImage>
#include <QLineEdit>
#include <QPixmap>
#include <QPushButton>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QTimer>

#include "pictocodemaindialog.h"
#include "pictocodemenudialog.h"
#include "pictocodeyximage.h"
#include "qtpictocodemaindialog.h"
#include "qtpictocodemenudialog.h"

namespace {

int n_errors = 0;

void check(const bool condition, const std::string& description)
{
  if (!condition)
  {
    std::cerr << "Test failed: " << description << '\n';
    ++n_errors;
  }
}

const std::string source_filename = "pictocode_test_source.png";
const std::string not_an_image_filename = "pictocode_test_not_an_image.txt";
const std::string result_filename = "pictocode_test_result.png";

/// An image with a dark and a light pixel
QImage create_source()
{
  QImage image(2, 1, QImage::Format_ARGB32);
  image.setPixel(0, 0, qRgba(10, 20, 30, 255));
  image.setPixel(1, 0, qRgba(200, 200, 200, 255));
  return image;
}

void test_yx_image()
{
  const ribi::p2c::YxImage image = ribi::p2c::ImageToImage(create_source());
  check(image.m_v.size() == 1, "The image has the height");
  check(image.m_v[0][0].r == 10, "Red");
  check(image.m_v[0][0].g == 20, "Green");
  check(image.m_v[0][0].b == 30, "Blue");
  check(image.m_v[0][0].a == 255, "Alpha");
}

void test_menu_dialog()
{
  ribi::p2c::MenuDialog d;
  for (const std::string arg: {"--about", "--help", "--history", "--licence", "--version"})
  {
    check(d.Execute( {"PicToCode", arg} ) == 0, "Command-line argument " + arg);
  }
  create_source().save(source_filename.c_str());
  const std::string h = "pictocode_test_pic.h";
  const std::string cpp = "pictocode_test_pic.cpp";
  check(d.Execute( {"PicToCode"} ) == 1, "Without arguments, show the help");
  const std::vector<std::vector<std::string>> invalid = {
    {"PicToCode", "-s"},
    {"PicToCode", "-f", source_filename, "-f", source_filename},
    {"PicToCode", "-f", "absent.png"},
    {"PicToCode", "-f", source_filename},
    {"PicToCode", "-f", source_filename, "-t", "qt", "-t", "qt"},
    {"PicToCode", "-f", source_filename, "-t", "java"},
    {"PicToCode", "-f", source_filename, "-t", "qt"},
    {"PicToCode", "-f", source_filename, "-t", "qt", "-c", cpp, "-c", cpp},
    {"PicToCode", "-f", source_filename, "-t", "qt", "-c", cpp},
    {"PicToCode", "-f", source_filename, "-t", "qt", "-c", cpp, "-e", h, "-e", h},
    {"PicToCode", "-f", source_filename, "-t", "qt", "-c", cpp, "-e", h, "-n", "A", "-n", "B"}
  };
  for (const auto& args: invalid)
  {
    check(d.Execute(args) == 1, "Invalid arguments");
  }
  check(d.Execute( {"PicToCode", "--image_file", source_filename, "--type", "nds", "--cpp_file", cpp, "--h_file", h, "--class_name", "MyPic"} ) == 0, "Create NDS code");
  check(QFile::exists(h.c_str()) && QFile::exists(cpp.c_str()), "The files are created");
  check(d.Execute( {"PicToCode", "-f", source_filename, "-t", "qt", "-c", cpp, "-e", h, "--silent"} ) == 0, "Create Qt code silently");
  std::remove(h.c_str());
  std::remove(cpp.c_str());
}

void test_main_dialog()
{
  for (const auto library: {ribi::p2c::GraphicsLibrary::nds, ribi::p2c::GraphicsLibrary::qt})
  {
    ribi::p2c::MainDialog d;
    d.SetInputImage(create_source());
    d.SetGraphicsLibrary(library);
    check(!d.ToHeaderFile().empty(), "ToHeaderFile");
    check(!d.ToImplementationFile().empty(), "ToImplementationFile");
  }
}

/// The filenames to select in the next file dialogs.
/// An empty filename cancels the file dialog
std::deque<std::string> filenames_to_select;

/// Handle every modal dialog regularly, so that a modal dialog does not block the test:
/// a file dialog selects the next filename, any other dialog is closed
void handle_modal_dialogs_regularly()
{
  QTimer * const timer = new QTimer(qApp);
  QObject::connect(timer, &QTimer::timeout, []()
    {
      QWidget * const w = QApplication::activeModalWidget();
      if (!w) return;
      QFileDialog * const file_dialog = qobject_cast<QFileDialog*>(w);
      if (file_dialog && !filenames_to_select.empty() && !filenames_to_select.front().empty())
      {
        // Type the filename, as a file dialog may not have read its folder yet
        file_dialog->findChild<QLineEdit*>("fileNameEdit")->setText(
          QDir::current().absoluteFilePath(filenames_to_select.front().c_str())
        );
        filenames_to_select.pop_front();
        static_cast<QDialog*>(file_dialog)->accept();
        return;
      }
      if (file_dialog && !filenames_to_select.empty()) filenames_to_select.pop_front();
      w->close();
    }
  );
  timer->start(100);
}

void test_qt_main_dialog()
{
  create_source().save(source_filename.c_str());
  ribi::p2c::QtMainDialog d;
  d.show();
  QPlainTextEdit * const code = d.findChild<QPlainTextEdit*>("edit_code");
  d.findChild<QRadioButton*>("radio_nds")->setChecked(true);
  d.findChild<QPushButton*>("button_convert")->click();
  check(!code->toPlainText().isEmpty(), "Convert the picture to NDS code");
  d.findChild<QRadioButton*>("radio_qt")->setChecked(true);
  d.findChild<QPushButton*>("button_convert")->click();
  check(!code->toPlainText().isEmpty(), "Convert the picture to Qt code");
  // Cancel selecting a file, then select a file
  filenames_to_select = { "", source_filename };
  d.findChild<QPushButton*>("button_select_file")->click();
  d.findChild<QPushButton*>("button_select_file")->click();
  check(filenames_to_select.empty(), "All file dialogs are shown");
  d.findChild<QPushButton*>("button_convert")->click();
  check(!code->toPlainText().isEmpty(), "Convert the selected picture");
}

void test_qt_menu_dialog()
{
  ribi::p2c::QtMenuDialog d;
  d.show();
  d.findChild<QPushButton*>("button_about")->click();
  d.findChild<QPushButton*>("button_start")->click();
  check(d.isVisible(), "The menu is visible");
  d.findChild<QPushButton*>("button_quit")->click();
  check(!d.isVisible(), "Quit closes the menu");
}

} //~namespace

int main(int argc, char * argv[])
{
  QApplication app(argc, argv);
  test_yx_image();
  test_menu_dialog();
  handle_modal_dialogs_regularly();
  test_main_dialog();
  test_qt_main_dialog();
  test_qt_menu_dialog();

  for (const std::string& filename: {source_filename, not_an_image_filename, result_filename})
  {
    std::remove(filename.c_str());
  }

  if (n_errors != 0)
  {
    std::cerr << n_errors << " test(s) failed\n";
    return EXIT_FAILURE;
  }
  std::cout << "All tests passed\n";
  return EXIT_SUCCESS;
}
