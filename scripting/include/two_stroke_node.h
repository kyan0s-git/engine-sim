#ifndef ATG_ENGINE_SIM_TWO_STROKE_NODE_H
#define ATG_ENGINE_SIM_TWO_STROKE_NODE_H

#include "object_reference_node.h"

#include "../../include/engine.h"
#include "../../include/two_stroke.h"

namespace es_script {

    class TwoStrokeNode : public ObjectReferenceNode<TwoStrokeNode> {
    public:
        TwoStrokeNode() { /* void */ }
        virtual ~TwoStrokeNode() { /* void */ }

        // Every cylinder gets its own crankcase and expansion chamber
        void generate(Engine *engine) const {
            for (int i = 0; i < engine->getCylinderCount(); ++i) {
                TwoStroke *twoStroke = engine->addOwnedObject(new TwoStroke);
                twoStroke->setParameters(m_parameters);
                engine->getChamber(i)->setTwoStroke(twoStroke);
            }
        }

    protected:
        virtual void registerInputs() {
            addInput("exhaust_port_opens", &m_parameters.exhaustPortOpens);
            addInput("transfer_port_opens", &m_parameters.transferPortOpens);
            addInput("exhaust_port_width", &m_parameters.exhaustPortWidth);
            addInput("transfer_port_width", &m_parameters.transferPortWidth);
            addInput("port_discharge", &m_parameters.portDischarge);
            addInput("crankcase_compression", &m_parameters.crankcaseCompression);
            addInput("reed_flow_rate", &m_parameters.reedFlowRate);
            addInput("reed_stiffness", &m_parameters.reedStiffness);
            addInput("scavenging", &m_parameters.scavenging);
            addInput("power_valve_speed", &m_parameters.powerValveSpeed);
            addInput("power_valve_height", &m_parameters.powerValveHeight);
            addInput("radiation", &m_parameters.radiation);
            addInput("silencer_cutoff", &m_parameters.silencerCutoff);
            addInput("intake_sound", &m_parameters.intakeSound);
            addInput("header_diameter", &m_parameters.pipe.headerDiameter);
            addInput("header_length", &m_parameters.pipe.headerLength);
            addInput("diffuser_length", &m_parameters.pipe.diffuserLength);
            addInput("belly_diameter", &m_parameters.pipe.bellyDiameter);
            addInput("belly_length", &m_parameters.pipe.bellyLength);
            addInput("baffle_length", &m_parameters.pipe.baffleLength);
            addInput("stinger_diameter", &m_parameters.pipe.stingerDiameter);
            addInput("stinger_length", &m_parameters.pipe.stingerLength);
            addInput("pipe_wall_temperature", &m_parameters.pipe.wallTemperature);

            ObjectReferenceNode<TwoStrokeNode>::registerInputs();
        }

        virtual void _evaluate() {
            setOutput(this);
            readAllInputs();
        }

        TwoStroke::Parameters m_parameters;
    };

} /* namespace es_script */

#endif /* ATG_ENGINE_SIM_TWO_STROKE_NODE_H */
